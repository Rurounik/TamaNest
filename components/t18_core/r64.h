// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>
#include <stdbool.h>

/* Rurounik R64. One per emulator instance, owned by the T18 task.
 * Never retain a pointer into a movable flash bank or the display worker. */
typedef struct {
    uint32_t fill, raw, source, list, blend, rgb;
    uint32_t fill_hash, pixel_hash, raw_hash, helper, helper_hash;
    uint32_t call[4], sp, lr;
    uint64_t started, changed;
    uint32_t windows, batches, words;
    unsigned line, job, layout;
    bool direct, pending, invalid, full, radio;
} R64Window;
extern R64Window t18_r64;
void t18_r64_reset(void);
void t18_r64_bind(void);
void t18_r64_restore(const uint8_t *state, const uint8_t *lcd);
void t18_r64_checkpoint(uint8_t *state, uint8_t *lcd);
