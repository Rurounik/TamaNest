// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>
#include <stdbool.h>

/* Rurounik R64. One per emulator instance, owned by the T18 task.
 * Never retain a pointer into a movable flash bank or the display worker. */
#define R69_RESPONSE_TICKS 28800000u /* 300 ms at the 96 MHz master clock */
typedef struct {
    uint32_t fill, raw, source, list, blend, rgb;
    uint32_t fill_hash, pixel_hash, raw_hash, helper, helper_hash;
    uint32_t call[4], sp, lr;
    uint64_t started, changed;
    uint64_t scroll_end, choice_end, key_until, response_until, room_since;
    uint32_t choice, item;
    uint32_t row_ticks;
    uint32_t windows, batches, words;
    unsigned line, job, layout;
    bool direct, pending, invalid, full, radio, panorama;
} R64Window;
extern R64Window t18_r64;
/* Each entry describes only its 64 KiB ROM bank, never guest RAM. */
extern uint8_t t18_search_banks[128];
extern uint32_t t18_room_page;
void t18_r64_reset(void);
void t18_r64_bind(void);
void t18_r64_restore(const uint8_t *state, const uint8_t *lcd, uint64_t cycles);
void t18_r64_checkpoint(uint8_t *state, uint8_t *lcd, uint64_t cycles);
