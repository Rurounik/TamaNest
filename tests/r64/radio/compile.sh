#!/usr/bin/env bash
set -eu
out=$1
root=.
source tests/r64/flags.sh
host_sources "$out"
radio=tests/r64/radio
cc -I"$radio" "${flags[@]}" "${defs[@]}" -shared -fPIC -Wl,-Bsymbolic,-z,defs "${sources[@]}" main/t18_nest_link.c main/mix_air.c "$radio/peer.c" -o "$out/peer1.so"
cp "$out/peer1.so" "$out/peer2.so"
