#!/usr/bin/env bash
set -euo pipefail

panel="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
command -v idf.py >/dev/null || { echo "Export ESP-IDF first." >&2; exit 1; }
: "${ESP_MATTER_PATH:?Export ESP-Matter first.}"

for board in onx3248g035 jc3248w535; do
    output="$panel/matter-dashboard/build/$board"
    idf.py -C "$panel/matter-dashboard" -B "$output" \
        -D "SDKCONFIG=$output/sdkconfig" \
        -D "PANEL_BOARD=$board" -D IDF_TARGET=esp32s3 build
done
