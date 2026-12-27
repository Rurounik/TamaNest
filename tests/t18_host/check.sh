#!/usr/bin/env bash
# Run from the source root. With positional arguments, also replay those local ROMs.
set -euo pipefail
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
core=components/t18_core
test=tests/t18_host
flags=(-std=gnu17 -O2 -ffunction-sections -fdata-sections -Wl,--gc-sections
    -DT18_HLE_FILL -DT18_HLE_COUNT -DT18_HLE_K2VIS -DT18_RAW_LABEL -DT18_FAST_LOOP
    -DT18_THUMB_FAST -DT18_ARM_FAST -DT18_PRES_PARA -DT18_LEAF -DT18_MEMO
    -DT18_IDLE_MEMO -DT18_CPU_SLOW=4 -DT18_RADIO -DT18_LINK -I"$core" -Imain -I"$test")
for variant in REFERENCE VERIFY; do
    cc "${flags[@]}" -DT18_WG_"$variant" "$test/raster.c" -o "$tmp/$variant"
    "$tmp/$variant" > "$tmp/$variant.log"
done
diff -u "$tmp/REFERENCE.log" "$tmp/VERIFY.log"
cat "$tmp/VERIFY.log"
cc "${flags[@]}" -DT18_WG_VERIFY "$test/replay.c" "$core/t18soc.c" main/t18_game.c -o "$tmp/replay"
for image in "$@"; do
    for q in 16 8 1; do "$tmp/replay" "$image" 60000 "$q"; done
done
