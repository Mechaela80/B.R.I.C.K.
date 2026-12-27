#!/bin/sh
# Replace the hardware boundary only. Use the firmware's installed ArduinoJson.
set -eu
cd "$(dirname "$0")/../.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
mkdir "$work/driver"
for name in Preferences Arduino WebServer HTTPClient NetworkClientSecure WiFi ESPmDNS DNSServer driver/i2s_std
do
    touch "$work/$name.h"
done
c++ -std=c++17 -fsanitize=address,undefined -fno-sanitize-recover=all -g -O1 \
    -I"$work" -Iinclude -Isrc -I.pio/libdeps/brick/ArduinoJson/src \
    test/host/scenarios.cpp -o "$work/brick"
TZ=UTC "$work/brick"
