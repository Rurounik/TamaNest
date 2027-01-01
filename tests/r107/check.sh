#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
set -euo pipefail
cd "$(dirname "$0")/../.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
# Source the actual GPIO numbers from the two board headers.
for board in 0 1; do
    if [ "$board" = 0 ]; then bsp=esp32_s3_touch_amoled_2_16; else bsp=esp32_s3_touch_lcd_1_54; fi
    sed -nE '/^#define BSP_.*\(GPIO_NUM_[0-9]+\)/s/GPIO_NUM_//p' "bsp/$bsp/include/bsp/$bsp.h" > "$tmp/pins.h"
    # Only the device interfaces are stubbed. Build both production battery drivers.
    sed '/^#include/d' main/battery_axp2101.c main/battery_lcd154.c >"$tmp/battery.inc"
    sed -n '/^static bool panel_wake_begin/,/^static void panel_wake_now/p' main/main.c >"$tmp/wake.inc"
    cc -std=gnu17 -Wall -Wextra -Werror -Wno-unused-parameter -Wno-unused-function \
       -O2 -DCONFIG_TAMANEST_BOARD_LCD154="$board" -I"$tmp" -Imain tests/r107/board.c -o "$tmp/check"
    (cd "$tmp" && ./check)
done
