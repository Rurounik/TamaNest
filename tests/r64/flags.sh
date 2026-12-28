#!/usr/bin/env bash
# Host compiler. The Xtensa backend itself runs only on the board.
core="$root/components/t18_core"
dir=tests/r64
defs=(-DT18_XJIT -DT18_HLE_FILL -DT18_HLE_COUNT -DT18_IDLE_MEMO -DT18_HLE_K2VIS
      -DT18_FAST_LOOP -DT18_CPU_SLOW=4 -DT18_RAW_LABEL -DT18_THUMB_FAST
      -DT18_ARM_FAST -DT18_PRES_PARA -DT18_LEAF -DT18_MEMO -DT18_RADIO -DT18_LINK)
flags=(-include stdio.h -O2 -std=gnu17 -fno-strict-aliasing -I"$core" -I"$root/main" -I"$dir/platform" -I"$dir/radio" -I"$dir")
sources=("$core/t18cpu.c" "$core/t18soc.c" "$root/main/t18_game.c")
# Compile the device ARM dispatcher (including native flash and the
# real Thumb fast path). Wavie's t18_xjit_on stays at its default 0.
# Only the temporary host copy replaces the two Xtensa-only barriers.
# Any attempt to emit or synchronize machine code aborts this test.
host_sources(){
    local out=$1
    cp "$core/t18cpu.c" "$out/t18cpu.c"
    sed -E 's/__asm__ volatile\("(isync|memw)"\);/abort();/g' "$core/t18xjit.c" >"$out/t18xjit.c"
    sources[0]="$out/t18cpu.c"
    sources+=("$dir/platform/shims.c")
    flags+=(-Werror=implicit-function-declaration -Wno-pointer-to-int-cast -Wno-int-to-pointer-cast)
}
