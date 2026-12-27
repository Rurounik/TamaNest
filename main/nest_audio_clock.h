// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>

/* Guest time consumed by one output block. Only an active ON/Meets
 * sound group can borrow from the 32 ms queue. The oscillator always
 * advances at the DAC rate. Do not fake a held note on a stopped CPU. */
static inline uint64_t nest_audio_advance(uint64_t ready,uint64_t block)
{
    if (ready >= 3 * block) return block;
    if (ready >= 2 * block) return block - block / 16;
    if (ready >= block) return block - block / 8;
    if (ready >= block - block / 4) return ready;
    return 0;
}
