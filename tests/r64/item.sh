#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Use the same save twice. Report in guest milliseconds, with the same
# video path, flash backend and native single-write fallback in both cases.
set -euo pipefail
if (( $# != 3 )); then
    echo "Usage: $0 ROM SHOP_SAVE KEYS" >&2
    exit 2
fi
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
bash tests/r64/build.sh "$tmp/host"
for mode in words replay;do
    echo "$mode"
    STEP_MS=2 "$tmp/host/$mode" "$1" "$2" "$tmp/$mode.sav" 19800 "$3" | tee "$tmp/$mode.txt"
done
grep -Eq 'words=[1-9]' "$tmp/replay.txt" || { echo 'No eligible purchase in this run' >&2;exit 1; }
LINK_BUSY=1 "$tmp/host/replay" "$1" "$2" "$tmp/link.sav" 19800 "$3"
"$tmp/host/replay" "$1" "$tmp/replay.sav" "$tmp/reload.sav" 23500 00000000000111122122211211
