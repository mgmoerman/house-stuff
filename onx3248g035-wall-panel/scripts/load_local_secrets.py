Import("env")

from pathlib import Path


token_file = Path(env["PROJECT_DIR"]) / ".secrets" / "influxdb-token"
if token_file.is_file():
    token = token_file.read_text(encoding="utf-8").strip()
    if token:
        env.Append(CPPDEFINES=[("INFLUX_TOKEN_VALUE", '\\"' + token + '\\"')])
