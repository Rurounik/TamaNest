#!/usr/bin/env bash
set -euo pipefail
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
c=components/nest_on
t=tests/nest_on
flags=(-std=gnu17 -O3 -fno-strict-aliasing -I"$c" -Imain -I"$t")
cc "${flags[@]}" -Dnest_draw=render_rows -c "$c/canvas.c" -o "$tmp/rows.o"
cc "${flags[@]}" "$c/arm.c" "$c/machine.c" "$c/radio.c" "$tmp/rows.o" \
   main/t18_game.c "$t/graphics.c" "$t/replay.c" -o "$tmp/test"
for image in "$@";do
    "$tmp/test" "$image" "${SAVE_IN:--}" "$tmp/temp.sav" "${DURATION:-18000}" "${KEYS:-1224100124222121141421422111}"
done
