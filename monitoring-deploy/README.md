# Monitoring configuration

`compose.yaml` runs InfluxDB and Grafana on loopback. Copy it to
`compose.local.yaml` to set the Grafana hostname and public URL. Create these
local files under `monitoring-deploy/secrets/` before starting the stack. Set
their permissions to `0600`.

- `influxdb_admin_username`
- `influxdb_admin_password`
- `influxdb_admin_token`
- `grafana_admin_password`

The Apache and nftables examples use placeholder hostnames and addresses. Set
your own values in local copies and review them before installing them. Use a
separate least-privilege InfluxDB token for each collector and for the display.

## Raspberry Pi temperature collector

Install the Python `requests` dependency and save the collector's token in
`~/.influxdb-token`, owned by the account running the collector. Set its
permissions to `0600`. Set `INFLUX_URL` to the full InfluxDB v2 write URL,
including the organization and bucket. With the example systemd service,
put the environment settings in `/etc/house-stuff/collector.env` outside the
repository.

```ini
INFLUX_URL=https://monitoring.example.com:8086/api/v2/write?org=home&bucket=home&precision=s
TEMPERATURE_SENSOR_ID=28-0316813352ff
```

`TEMPERATURE_SENSOR_ID` is optional and defaults to the existing living-room
sensor. Use an empty value to run the weather collector alone. Set
`INFLUX_TOKEN_FILE` only if using a different token-file path.

The legacy Emoncms collectors read `EMONCMS_URL` and `EMONCMS_API_KEY` from
their local service environment. Replace any legacy key previously published
in Git history before running those scripts.
