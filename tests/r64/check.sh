#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Start at home, with an adult pet and an unlocked store.
set -euo pipefail
if (( $# != 2 && $# != 3 )); then
    echo "Usage: $0 ROM ROOM_SAVE [DRESS_SAVE]" >&2
    exit 2
fi
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
run="$tmp/host/replay"
bash tests/r64/build.sh "$tmp/host"
keys=0200200200102441
"$run" "$1" "$2" "$tmp/normal.sav" 12500 "$keys" >"$tmp/normal"
SPLIT=1 "$run" "$1" "$2" "$tmp/split.sav" 12500 "$keys" >"$tmp/split"
cat "$tmp/normal" "$tmp/split"
grep -Eq 'split=[1-9]' "$tmp/split"
cmp "$tmp/normal.sav" "$tmp/split.sav"
for m in 0 1 2;do
    DRAW_MODE=$m STEP_MS=2 "$run" "$1" "$2" "$tmp/m$m.sav" 12500 "$keys"
done
RESET_MS=500 CHECK_BOOT=1 FIRST_MS=82000 "$run" "$1" "$2" "$tmp/reset.sav" 95000 2
"$run" "$1" "$2" "$tmp/park.sav" 18000 111111212
"$run" "$1" "$2" "$tmp/shop.sav" 18000 11111122
if (( $# == 3 ));then
    FIRST_MS=50 HELD_MS=46 GAP_MS=104 "$run" "$1" "$3" "$tmp/dress.sav" 16200 "$(printf '1%.0s' {1..97})"
fi
