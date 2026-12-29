#!/usr/bin/env bash
# Mock ESP-IDF and the RF medium only. No private cartridges or snapshots.
set -eu
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
mkdir -p "$tmp/freertos" "$tmp/driver"
for h in esp_err esp_attr esp_heap_caps esp_now esp_wifi esp_random esp_timer esp_log freertos/FreeRTOS freertos/task driver/usb_serial_jtag; do
    touch "$tmp/$h.h"
done
cc -O2 -std=gnu17 -Wall -Wextra -Werror -I"$tmp" -Imain tests/r78/worker.c main/mix_air.c -o "$tmp/worker"
"$tmp/worker"
# Compile the optional two-cartridge bench without providing any game data.
cc -O2 -std=gnu17 -Imain -Icomponents/dmc -c tests/digivice_link.c -o "$tmp/link.o"
cc -O2 -std=gnu17 -Imain -DTGZ_TEST_LINK tests/tamagezi.c main/tamagezi.c main/mix_air.c -o "$tmp/tgz"
