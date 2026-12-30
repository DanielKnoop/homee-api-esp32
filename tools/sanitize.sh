#!/usr/bin/env bash
# Host suite with instrumentation, using the same libraries as pio test -e native.
set -euo pipefail
tmp=$(mktemp -d)
trap 'rm -f "$tmp/unity.o" "$tmp/tests" "$tmp/discovery" "$tmp/nodejson"; rmdir "$tmp"' EXIT
deps=.pio/libdeps/native
flags=(-fsanitize=address,undefined,float-cast-overflow -fno-sanitize-recover=all
       -fno-omit-frame-pointer -O1 -DUNITY_INCLUDE_DOUBLE -DUNITY_DOUBLE_PRECISION=1e-9)
"${CC:-cc}" "${flags[@]}" -c "$deps/Unity/src/unity.c" -o "$tmp/unity.o"
"${CXX:-c++}" "${flags[@]}" -std=c++17 -I src -I test/mocks -include Arduino.h \
  -DARDUINOJSON_ENABLE_ARDUINO_STRING=1 -I "$deps/ArduinoJson/src" -I "$deps/Unity/src" \
  src/virtualHomee/{node,nodeattributes,nodes}.cpp test/test_attribute_numbers/*.cpp \
  "$tmp/unity.o" -o "$tmp/tests"
"$tmp/tests"
"${CXX:-c++}" "${flags[@]}" -std=c++17 -I src -I test/mocks -include Arduino.h \
  -I "$deps/Unity/src" test/test_discovery/*.cpp "$tmp/unity.o" -o "$tmp/discovery"
"$tmp/discovery"
"${CXX:-c++}" "${flags[@]}" -std=c++17 -I src -I test/mocks -include Arduino.h \
  -DARDUINOJSON_ENABLE_ARDUINO_STRING=1 -I "$deps/ArduinoJson/src" -I "$deps/Unity/src" \
  src/virtualHomee/{node,nodeattributes,nodes}.cpp test/test_node_json/*.cpp \
  "$tmp/unity.o" -o "$tmp/nodejson"
"$tmp/nodejson"
