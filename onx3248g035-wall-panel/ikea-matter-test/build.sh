#!/usr/bin/env bash
set -eo pipefail

test_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
workspace="$(cd "$test_dir/../.." && pwd)"
idf="${IKEA_TEST_IDF_PATH:-$workspace/ikea-matter-test-idf}"
matter="${IKEA_TEST_MATTER_PATH:-$workspace/ikea-matter-test-sdk}"

source "$idf/export.sh"
export ESP_MATTER_PATH="$matter"
source "$matter/export.sh"
cd "$matter/examples/controller"
output="${IKEA_TEST_BUILD_DIR:-$test_dir/build}"

idf.py -B "$output" \
  -D "SDKCONFIG=$output/sdkconfig.generated" \
  -D "SDKCONFIG_DEFAULTS=sdkconfig.defaults;$test_dir/sdkconfig.defaults" \
  -D IDF_TARGET=esp32s3 build
