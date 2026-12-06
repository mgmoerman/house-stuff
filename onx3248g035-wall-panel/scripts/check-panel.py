#!/usr/bin/env python3
"""Exercise the shared firmware's read-only navigation over its USB diagnostics."""

import argparse
import time

import serial


def run_panel_checks(port, require_live_data, require_solar_data):
    def send(command):
        port.write(f"panel {command}\n".encode("ascii"))

    def read_reply(command, prefix):
        # Drop asynchronous logs and responses left over from an earlier request.
        port.reset_input_buffer()
        send(command)
        deadline = time.monotonic() + 4
        while time.monotonic() < deadline:
            response = port.readline().decode("utf-8", errors="replace").strip()
            if response.startswith(prefix):
                return response[len(prefix):]
        raise RuntimeError(f"No reply to {command}. Check USB and the installed firmware.")

    def read_state():
        route, *values = read_reply("state", "PANEL STATE ").split()
        return route, *map(int, values)

    def expect(route, command=None, pump=None, period=None):
        if command:
            send(command)
            time.sleep(0.65)
        state = read_state()
        if state[0] != route or (pump is not None and state[1] != pump) or (
            period is not None and state[2] != period
        ):
            raise RuntimeError(f"{command}: expected {route}, pump {pump}, range {period}; got {state}")
        print(f"PASS {command or 'state'} → {route}", flush=True)
        return state

    def tap(x, y, route, **expected):
        return expect(route, f"tap {x} {y}", **expected)

    try:
        # First tap wakes the panel if it was asleep. It is also harmless on Home.
        expect("home", "page 0")
        tap(163, 46, "home")
        if require_live_data or require_solar_data:
            deadline = time.monotonic() + 120
            while not read_state()[-1]:
                if time.monotonic() >= deadline:
                    raise RuntimeError("The live dashboard refresh did not complete")
                time.sleep(2)

        tap(160, 462, "home")
        # A tap on an arrow wakes the display without activating that arrow.
        tap(167, 25, "home")
        tap(292, 25, "home")
        tap(292, 25, "lighting")
        if int(read_reply("lights", "PANEL LIGHTS ")):
            tap(60, 85, "light-detail")
            tap(25, 27, "lighting")
        else:
            print("SKIP lamp detail: no paired lamp is currently discoverable", flush=True)
        for route in ("heat-pumps", "weather", "settings"):
            tap(292, 25, route)
        tap(292, 25, "settings")
        for route in ("weather", "heat-pumps", "lighting", "home"):
            tap(247, 25, route)
        tap(247, 25, "home")

        def check_history_tabs(route, coverage_mask, pump=None, require_data=require_live_data):
            for period, x in enumerate((42, 119, 196, 273)):
                state = tap(x, 80, route, pump=pump, period=period)
                if require_data and not (state[coverage_mask] & (1 << period)):
                    raise RuntimeError(f"Missing data in {route}, pump {pump}, range {period}")

        tap(80, 95, "temperature-history")
        check_history_tabs("temperature-history", coverage_mask=5)
        tap(25, 27, "home")
        tap(220, 95, "weather")
        expect("home", "page 0")
        tap(80, 410, "energy-history")
        check_history_tabs("energy-history", coverage_mask=3)
        tap(25, 27, "home")

        tap(242, 410, "solar-history")
        check_history_tabs("solar-history", coverage_mask=6, require_data=require_solar_data)
        tap(25, 27, "home")

        for pump, y in enumerate((251, 325)):
            tap(242, y, "pump-history", pump=pump)
            tap(25, 27, "home")
        tap(292, 25, "lighting")
        tap(292, 25, "heat-pumps")
        for pump, y in enumerate((140, 340)):
            tap(145, y, "pump-history", pump=pump)
            check_history_tabs("pump-history", coverage_mask=4, pump=pump)
            tap(25, 27, "heat-pumps")

        expect("settings", "page 3")
        for x, y, route in (
            (80, 125, "general-settings"),
            (230, 125, "sources"),
            (80, 255, "external"),
            (230, 255, "display"),
            (155, 385, "diagnostics"),
        ):
            tap(x, y, route)
            tap(25, 27, "settings")
    finally:
        send("page 0")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("port", help="Panel USB serial port")
    parser.add_argument("--live-data", action="store_true", help="Require populated power and pump history ranges")
    parser.add_argument("--solar-data", action="store_true", help="Require populated solar history ranges")
    args = parser.parse_args()
    with serial.Serial(args.port, 115200, timeout=0.3, write_timeout=2) as port:
        run_panel_checks(port, args.live_data, args.solar_data)


if __name__ == "__main__":
    main()
