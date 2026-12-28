#!/usr/bin/env bash
# Two independent machines. Start with a pet in the room on each side.
set -euo pipefail
if (( $# != 4 && $# != 7 )); then
    echo "Usage: $0 ON_ROM ON_SAVE MEETS_ROM MEETS_SAVE [ON_SCOOTER_SAVE ON_WAIT MEETS_WAIT]" >&2
    exit 2
fi
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
dir=tests/r64/radio
bash "$dir/compile.sh" "$tmp"
run_pair(){
    local name=$1
    shift
    python3 -B "$dir/pair.py" "$tmp" "$@" --step "${STEP_MS:-1}" 2>"$tmp/$name.log" || {
        cat "$tmp/$name.log" >&2
        return 1
    }
    if [[ "$name" != app ]]; then
        [[ $(grep -c 'complete 1 lost 0' "$tmp/$name.log") == 2 ]]
        ! grep -Eq 'overflow [1-9]|expired [1-9]' "$tmp/$name.log" || return 1
    fi
    echo "$name passed"
}
run_pair playdate "$1" "$2" 111122202 "$3" "$4" 1111222 --ms 21000
run_pair reverse "$1" "$2" 1111222 "$3" "$4" 11112222 --ms 21000
run_pair visit "$1" "$2" 11112211122202 "$3" "$4" 1111221112122 --ms 23700
run_pair delay "$1" "$2" 111122202 "$3" "$4" 0000000000001111222 --ms 27800
run_pair loss "$1" "$2" 111122202 "$3" "$4" 1111222 --delay 9 --drop 15 --ms 24500
SIM_FAIL_FIRST=1 run_pair retry "$1" "$2" 111122202 "$3" "$4" 1111222 --ms 21000
run_pair app "$1" "$2" 111121122222 "$3" "$4" 111121112222 --ms 10500 --phone
run_pair two_on "$1" "$2" 111122202 "$1" "$2" 1111222 --ms 21000
run_pair two_meets "$3" "$4" 111122202 "$3" "$4" 1111222 --ms 21000
if (( $# == 7 )); then
    run_pair waiting "$1" "$6" 2 "$3" "$7" 0 --ms 16000
    run_pair gift "$1" "$5" 1111221222112202 "$3" "$4" 0011112212122 --ms 39200 --states "$tmp/gift"
fi
