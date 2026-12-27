#!/usr/bin/env bash
# Run from the repository root. Supply your own ROM paths to enable replay.
set -euo pipefail
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
c=components/nest_on
t=tests/nest_on
flags=(-std=gnu17 -O3 -Wall -Werror -Wno-unused-function -Wno-unused-variable
    -fno-strict-aliasing -I"$c" -Imain -I"$t")
sources=("$c"/*.c main/t18_game.c "$t/replay.c")
cc "${flags[@]}" "$t/audio.c" -o "$tmp/audio"
"$tmp/audio"
cc "${flags[@]}" "${sources[@]}" -o "$tmp/core"
cc "${flags[@]}" -DNEST_REFERENCE "${sources[@]}" -o "$tmp/step"
"$tmp/core"
"$tmp/step"
for image in "$@"; do
    for keys in '' '12241001242221'; do
        "$tmp/core" "$image" - "$tmp/core.sav" 16500 "$keys" >"$tmp/core.log"
        "$tmp/step" "$image" - "$tmp/step.sav" 16500 "$keys" >"$tmp/step.log"
        cmp "$tmp/core.sav" "$tmp/step.sav"
        diff -u "$tmp/step.log" "$tmp/core.log"
        cat "$tmp/core.log"
        SPLIT=1 "$tmp/core" "$image" - "$tmp/restart.sav" 16500 "$keys" >"$tmp/reload.log"
        # A fresh panel can repeat its first frame. Compare the sequence of
        # distinct pictures and all tone samples across a device restart.
        diff -u <(cut -d' ' -f1-2 "$tmp/core.log") <(cut -d' ' -f1-2 "$tmp/reload.log")
        cmp "$tmp/core.sav" "$tmp/restart.sav"
    done
done
