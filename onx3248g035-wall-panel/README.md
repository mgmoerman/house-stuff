# ESP32 wall panel

Portrait dashboard for the ONX3248G035 and JC3248W535. The home screen reads
temperatures and history from InfluxDB and conditions from Open-Meteo.
Use **Woonkamer** and **Kantoor** on Home to turn a room’s lights on or off.
Automatic room assignment uses lamp names starting with Woonkamer, Living room,
Kantoor, or Office. Use **Kamer** in a lamp’s details to override its assignment
on the panel. Tap **Binnen** to open temperature history.

Use the arrows at the top to move between the five main pages. Tap **Buiten**
or navigate to **Weer** for Elburg’s current
conditions, six hourly forecasts, and five upcoming days. The
Matter builds for both panels include IKEA lighting control. The heat-pump and power
pages can show empty states when their sources are unavailable.

The heat-pump overview reads the latest supply (`-ta`), return (`-tr`),
and delta (`-dt`) temperatures plus individual power in the configured
InfluxDB bucket. The `6kw` sensors feed **Woonkamer** and the `9kw` sensors
feed **Overige ruimtes**. The dashboard treats a pump above 300 W as active.
Readings older than five minutes are unavailable. Tap either heat pump for
supply and return history. The indoor temperature, Verbruik and heat-pump history screens share
the same tabs for 3 hours, 24 hours, 7 days and 30 days. The indoor temperature
screen compares the living-room and outdoor readings.
Home shows separate Woonkamer and Overige ruimtes heat-pump cards. Tapping
either card opens that pump's history. The Verbruik WP card and history show
heat-pump consumption. The 3-hour and 24-hour plots use kW. Longer ranges
show estimated kWh from observed minute-average power readings. The
`WP ca.` label identifies the estimate, and gaps mark time without readings.

Zonnepanelen defaults to the Growatt production meter in InfluxDB
(`home`, `power`, `value`, sensor `growatt-8kw`). Change the source in
**Instellingen → Bronnen → Zonnepanelen**. The configured field must contain
numeric power readings in watts. An empty bucket uses the panel's default
InfluxDB bucket. The Home card displays the latest reading from the last
15 minutes in kW, and the four history tabs plot average production in kW.


## Configure locally

Use the last page, **Instellingen**, to set Wi-Fi in **Algemeen**,
InfluxDB in **Bronnen**, and 1-Wire or Matter pairing in **Extern**. Set a
unique remote-management password in **Algemeen** to enable the local HTTP
interface. Log in at `http://<device-ip>/` as `admin`. The address is shown
under **Algemeen** and **Diagnose**. Keep the interface on a trusted LAN.

For pre-provisioning, copy `include/AppConfig.example.h` to
`include/AppConfig.local.h` and enter the local settings. Put the Influx token
in `.secrets/influxdb-token` with permissions `0600`. Both files are ignored.
For a legacy Matter commissioning test, `PANEL_LEGACY_MATTER_PEERS` can be
defined in the local header as a list of existing node IDs and bridge flags.
Ordinary pairing saves the list on the device. Setup codes are entered through
the pairing UI.

Saved device settings take precedence over compiled defaults. Keep config
exports and firmware built with credentials private.

For 1-Wire, choose a confirmed free GPIO in **Extern**. Use 3.3 V, ground,
and a 4.7 kΩ pull-up from DATA to 3.3 V. Keep the pin free of alternate
peripheral functions.

## Build locally

The release targets for both panels use the same Matter application. Install
the board libraries with PlatformIO from this directory:

```sh
pio pkg install -e onx3248g035 -e jc3248w535
```

Install ESP-IDF **v5.5.5** and ESP-Matter at
**71d5d9b787f71e9c3795bcadd19dd0a506b51b2c**, including their submodules and
tools, outside this repository. For the SDK adjustments used by the verified
local build, see [Matter build patches](matter-dashboard/patches/README.md).

```sh
. /path/to/esp-idf/export.sh
export ESP_MATTER_PATH=/path/to/esp-matter
. "$ESP_MATTER_PATH/export.sh"
scripts/build-matter-panels.sh
```

The check builds both boards with the same application features. The two
images are under `matter-dashboard/build/onx3248g035/` and
`matter-dashboard/build/jc3248w535/`. The board choice changes the display
and touch drivers. Both Matter images include IKEA commissioning and control,
InfluxDB, weather, the settings pages, and USB screenshots. PlatformIO-only
builds are available for driver development without Matter.

Check the board label and USB port before flashing. For an existing Matter
installation with the same partition layout, use an app-only update to
preserve saved settings and pairings. A panel moving from the Arduino-only
build needs an initial Matter installation and may need reconfiguration.
On each board, check boot, display and touch, live data, and IKEA pairing
and control before releasing firmware.

## Memory allocation

Reserve internal RAM for Wi-Fi, DMA buffers that require it, and code or data
that must remain accessible while the flash cache is disabled. Put large
display buffers, history arrays, and application caches in PSRAM when their
consumers support it. The Matter dashboard uses PSRAM for mbed TLS working
memory and the data-fetch task's stack. The firmware also prefers PSRAM for
ordinary allocations of 1 KiB or more. Keep explicit internal allocations
for hardware and for task stacks that need to access flash.

When adding a feature such as heat-pump history, check the internal heap's
minimum free space and largest free block with Wi-Fi, Matter, and HTTPS active
together. Check that the panel can boot, reconnect, refresh data, and accept
touch input under that load.

## Release checks

Build both panel targets, then run the USB regression suite once per panel.
Use a Python environment with `pyserial` installed.

```bash
./scripts/build-matter-panels.sh
python3 scripts/check-panel.py /dev/cu.usbmodem2101 --live-data --solar-data
```

The suite taps the top arrows in both directions, checks the first and last
page boundaries and the wake touch, then checks Home shortcuts, history ranges,
settings sections and back buttons. With `--live-data`, it also requires
InfluxDB coverage for each temperature, energy and heat-pump range. Use `--solar-data` to also require readings in all four solar ranges. Provisioned panels
need Wi-Fi and live sources for that check. Run without the flag to check
navigation on a bench unit with no data.

For each board, also check physical taps on the navigation arrows, vertical scrolling,
backlight sleep and wake, and visual alignment. Verify the Wi-Fi scanner and
remote management login, weather and temperature readings, and the settings
keyboard and save/reboot flow. Use a test lamp to check discovery, its detail
controls, tap and drag on the switch, and room and group actions. Test Matter
pairing and network changes against a test setup before touching a live
configuration. Record passing checks and anything skipped in the PR.
