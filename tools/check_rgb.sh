#!/usr/bin/env bash
set -euo pipefail
tmp=$(mktemp -d)
trap 'rm -f "$tmp/check_rgb"; rmdir "$tmp"' EXIT
"${CXX:-c++}" -O2 -std=c++17 -I src -I test/mocks -include Arduino.h \
  -DARDUINOJSON_ENABLE_ARDUINO_STRING=1 -I .pio/libdeps/native/ArduinoJson/src \
  tools/check_rgb.cpp src/virtualHomee/nodeattributes.cpp -o "$tmp/check_rgb"
"$tmp/check_rgb"
