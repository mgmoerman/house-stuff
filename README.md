# House Stuff

Home monitoring, heating automation, and a wall-mounted dashboard. The Raspberry
Pis and the ESP32 have separate jobs and can run independently.

| Part | Role | Start here |
| --- | --- | --- |
| ESP32-S3 wall panel | Displays living-room and outdoor temperature, history and weather. It also controls IKEA lighting over Matter and provides views for heat-pump telemetry. | [Firmware and local setup](onx3248g035-wall-panel/README.md) |
| Two Raspberry Pis | One Pi per Panasonic Aquarea heat pump. Each controller can use electricity prices and temperature readings to decide when its relay should open or close, subject to the configured limits. | [Relay wiring and controller setup](PHYSICAL_INSTALLATION.md) |
| InfluxDB and Grafana | Store and graph readings from the temperature collectors and meters. | [Monitoring setup](monitoring-deploy/README.md) |
| P1 electricity meter | The repository already contains a serial reader. Connecting it to the house meter and integrating its data into the dashboard are future work. | [P1 collector](p1-influxdb.py) |

The ESP32 reads indoor and outdoor temperature from InfluxDB and gets weather
conditions and daily bounds from Open-Meteo. The heat-pump and energy views can
show empty states where their data sources are still missing.

## Working on the project

Clone the repository, pull the latest default branch, and make changes on a
descriptive task branch. Build and test locally, then push the branch and open
one pull request for the change. Review the diff before merging. Pull the
merged branch before building a release, and flash the firmware from the local
build.

```sh
git clone https://github.com/mgmoerman/house-stuff.git
cd house-stuff
git pull --ff-only
git switch -c describe-the-change
python3 -m unittest discover
```

Local firmware builds are described in the [wall-panel guide](onx3248g035-wall-panel/README.md).
Actual Wi-Fi credentials, remote-management passwords, InfluxDB tokens, and
Matter setup codes belong in the device settings or ignored local files.
Hardware sensor IDs and example schemas can be included in source. Treat
device configuration exports, provisioned firmware binaries, live screenshots,
and firmware backups as local files.
