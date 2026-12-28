#!/usr/bin/env bash
# From the source root, pass a new directory for the build and test output.
set -euo pipefail
out=$1
mkdir "$out"
root=.
source tests/r64/flags.sh
host_sources "$out"
defs+=(-DR64_CAPTURE_TEST)
cc -I main "$dir/pacing.c" -o "$out/pace"
"$out/pace"
python3 -B "$dir/build_targets.py"
cc "${flags[@]}" "${defs[@]}" "${sources[@]}" "$dir/replay.c" -o "$out/replay" "${@:2}"
cc "${flags[@]}" "${defs[@]}" -DR64_SINGLE_WRITES "${sources[@]}" "$dir/replay.c" -o "$out/words" "${@:2}"
