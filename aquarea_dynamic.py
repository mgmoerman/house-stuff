#!/usr/bin/env python3
"""Fail-safe dynamic-price controller for two Panasonic Aquarea heat pumps.

Dry-run is the default. Use --live only after checking sensor IDs, GPIO pins and
relay polarity. A HIGH GPIO energises a relay and opens its NC contact, thereby
blocking the heat pump. Any data error releases both pumps.
"""

from __future__ import annotations

import argparse
import json
import logging
import signal
import sys
import time
import urllib.parse
import urllib.request
from dataclasses import dataclass
from datetime import datetime, timedelta, timezone
from pathlib import Path
from typing import Any
from zoneinfo import ZoneInfo

NL = ZoneInfo("Europe/Amsterdam")
API = "https://public.api.energyzero.nl/public/v1/prices"
LOG = logging.getLogger("aquarea-dynamic")


@dataclass
class PumpState:
    blocked_since: datetime | None = None
    released_at: datetime | None = None


class Relay:
    def __init__(self, pin: int, live: bool) -> None:
        self.pin, self.live, self.blocked = pin, live, False
        self.device = None
        if live:
            from gpiozero import OutputDevice  # type: ignore
            # active_high=True: on() energises relay; initial off keeps NC closed.
            self.device = OutputDevice(pin, active_high=True, initial_value=False)

    def set_blocked(self, blocked: bool) -> None:
        if blocked == self.blocked:
            return
        if self.device:
            self.device.on() if blocked else self.device.off()
        self.blocked = blocked
        LOG.warning("GPIO %s -> %s%s", self.pin, "BLOCK" if blocked else "RELEASE", " (dry-run)" if not self.live else "")

    def close(self) -> None:
        self.set_blocked(False)
        if self.device:
            self.device.close()


def load_config(path: Path) -> dict[str, Any]:
    with path.open(encoding="utf-8") as handle:
        cfg = json.load(handle)
    required = {"poll_seconds", "price", "safety", "pumps"}
    missing = required - cfg.keys()
    if missing:
        raise ValueError(f"missing config keys: {', '.join(sorted(missing))}")
    if cfg["price"]["release_eur_kwh"] >= cfg["price"]["block_eur_kwh"]:
        raise ValueError("release_eur_kwh must be below block_eur_kwh (hysteresis)")
    return cfg


def read_w1(sensor_id: str | None) -> float | None:
    if not sensor_id:
        return None
    path = Path("/sys/bus/w1/devices") / sensor_id / "w1_slave"
    text = path.read_text(encoding="ascii")
    lines = text.splitlines()
    if len(lines) < 2 or not lines[0].rstrip().endswith("YES") or "t=" not in lines[1]:
        raise ValueError(f"invalid 1-Wire reading from {sensor_id}")
    value = int(lines[1].rsplit("t=", 1)[1]) / 1000.0
    if not -55.0 <= value <= 125.0:
        raise ValueError(f"implausible temperature {value} C from {sensor_id}")
    return value


def _number(item: dict[str, Any], names: tuple[str, ...]) -> float | None:
    for name in names:
        value = item.get(name)
        if isinstance(value, (int, float)):
            return float(value)
        if isinstance(value, dict):
            for nested in ("incl", "value", "amount"):
                if isinstance(value.get(nested), (int, float)):
                    return float(value[nested])
    return None


def fetch_prices(now: datetime, cfg: dict[str, Any]) -> list[tuple[datetime, datetime, float]]:
    query = urllib.parse.urlencode({
        "energyType": "ENERGY_TYPE_ELECTRICITY",
        "date": now.astimezone(NL).strftime("%d-%m-%Y"),
        "interval": "INTERVAL_HOUR",
    })
    request = urllib.request.Request(f"{API}?{query}", headers={"Accept": "application/json", "User-Agent": "aquarea-dynamic/1"})
    with urllib.request.urlopen(request, timeout=cfg["price"].get("timeout_seconds", 10)) as response:
        payload = json.load(response)
    items = payload.get("prices") or payload.get("data") or []
    result: list[tuple[datetime, datetime, float]] = []
    for item in items:
        raw_start = item.get("readingDate") or item.get("timestamp") or item.get("start") or item.get("from")
        if not raw_start:
            continue
        start = datetime.fromisoformat(str(raw_start).replace("Z", "+00:00")).astimezone(timezone.utc)
        raw_end = item.get("end") or item.get("till")
        end = datetime.fromisoformat(str(raw_end).replace("Z", "+00:00")).astimezone(timezone.utc) if raw_end else start + timedelta(hours=1)
        price = _number(item, ("all_in_with_vat", "priceWithTax", "price", "value"))
        if price is None:
            continue
        # Some market APIs express EUR/MWh; EnergyZero commonly returns EUR/kWh.
        if abs(price) > 10:
            price /= 1000.0
        price += float(cfg["price"].get("adjustment_eur_kwh", 0.0))
        result.append((start, end, price))
    if not result:
        raise ValueError("price API returned no usable hourly entries")
    return result


def current_price(prices: list[tuple[datetime, datetime, float]], now: datetime) -> float:
    utc_now = now.astimezone(timezone.utc)
    matches = [price for start, end, price in prices if start <= utc_now < end]
    if len(matches) != 1:
        raise ValueError(f"expected one current price, found {len(matches)}")
    return matches[0]


def decide(state: PumpState, now: datetime, price: float, room: float | None, outside: float | None, cfg: dict[str, Any]) -> tuple[bool, str]:
    safety, pcfg = cfg["safety"], cfg["price"]
    if outside is None or room is None:
        return False, "required safety sensor missing"
    if outside <= safety["min_outside_c"]:
        return False, "outside-temperature safety"
    if room <= safety["min_room_c"]:
        return False, "comfort-temperature safety"
    if state.blocked_since and now - state.blocked_since >= timedelta(minutes=safety["max_block_minutes"]):
        return False, "maximum block duration"
    if state.blocked_since:
        return (price > pcfg["release_eur_kwh"], "price remains high" if price > pcfg["release_eur_kwh"] else "price below release threshold")
    if state.released_at and now - state.released_at < timedelta(minutes=safety["min_release_minutes"]):
        return False, "minimum release interval"
    return (price > pcfg["block_eur_kwh"], "price above block threshold" if price > pcfg["block_eur_kwh"] else "price below block threshold")


def run(config_path: Path, live: bool, once: bool) -> int:
    cfg = load_config(config_path)
    relays = {p["name"]: Relay(int(p["gpio_bcm"]), live) for p in cfg["pumps"] if p.get("enabled", True)}
    states = {name: PumpState() for name in relays}
    stopped = False

    def stop(*_: object) -> None:
        nonlocal stopped
        stopped = True

    signal.signal(signal.SIGTERM, stop)
    signal.signal(signal.SIGINT, stop)
    try:
        while not stopped:
            now = datetime.now(timezone.utc)
            try:
                price = current_price(fetch_prices(now, cfg), now)
                outside = read_w1(cfg["sensors"].get("outside"))
                LOG.info("price=EUR %.4f/kWh outside=%s", price, outside)
                for pump in cfg["pumps"]:
                    name = pump["name"]
                    if name not in relays:
                        continue
                    room = read_w1(pump.get("room_sensor"))
                    supply = read_w1(pump.get("supply_sensor"))
                    ret = read_w1(pump.get("return_sensor"))
                    blocked, reason = decide(states[name], now, price, room, outside, cfg)
                    prior = relays[name].blocked
                    relays[name].set_blocked(blocked)
                    if blocked and not prior:
                        states[name].blocked_since = now
                    elif prior and not blocked:
                        states[name].blocked_since, states[name].released_at = None, now
                    LOG.info("pump=%s room=%s supply=%s return=%s blocked=%s reason=%s", name, room, supply, ret, blocked, reason)
            except Exception:
                LOG.exception("control cycle failed; releasing all pumps")
                for relay in relays.values():
                    relay.set_blocked(False)
            if once:
                break
            time.sleep(max(30, int(cfg["poll_seconds"])))
    finally:
        for relay in relays.values():
            relay.close()
    return 0


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--config", type=Path, default=Path(__file__).with_name("aquarea_dynamic.json"))
    parser.add_argument("--live", action="store_true", help="actually drive GPIO outputs")
    parser.add_argument("--once", action="store_true", help="run one cycle and exit")
    parser.add_argument("--verbose", action="store_true")
    args = parser.parse_args()
    logging.basicConfig(level=logging.DEBUG if args.verbose else logging.INFO, format="%(asctime)s %(levelname)s %(message)s")
    try:
        return run(args.config, args.live, args.once)
    except Exception as exc:
        LOG.error("startup failed: %s", exc)
        return 2


if __name__ == "__main__":
    sys.exit(main())
