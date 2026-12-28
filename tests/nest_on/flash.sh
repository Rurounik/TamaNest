#!/usr/bin/env bash
# Replay a local save that is about to program flash. No external downloads.
# Arguments: ROM SAVE MILLISECONDS KEYS. Keys start at 2000 ms, 800 ms apart.
set -euo pipefail
test "$#" = 4 || { echo "Usage: $0 ROM SAVE MILLISECONDS KEYS" >&2; exit 2; }
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
c=components/nest_on
t=tests/nest_on
ccflags=(-std=gnu17 -O3 -fno-strict-aliasing -I"$c" -Imain -I"$t")
src=("$c"/*.c main/t18_game.c "$t/replay.c")
cc "${ccflags[@]}" -DNEST_SERIAL_CYCLE_TEST "${src[@]}" -o "$tmp/batched"
cc "${ccflags[@]}" -DNEST_SERIAL_REFERENCE -DNEST_REFERENCE "${src[@]}" -o "$tmp/serial"
cc "${ccflags[@]}" "${src[@]}" -o "$tmp/normal"
cc "${ccflags[@]}" -DNEST_PAGE_REFERENCE "${src[@]}" -o "$tmp/edges"
for impl in batched serial normal edges; do
    "$tmp/$impl" "$1" "$2" "$tmp/$impl.sav" "$3" "$4" > "$tmp/$impl.log"
done
# Compare both original serial timing and the production timing model.
diff -u "$tmp/serial.log" "$tmp/batched.log"
cmp "$tmp/serial.sav" "$tmp/batched.sav"
diff -u "$tmp/edges.log" "$tmp/normal.log"
cmp "$tmp/edges.sav" "$tmp/normal.sav"
cat "$tmp/batched.log" "$tmp/normal.log"
