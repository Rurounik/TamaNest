// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "tc.h"

/* The Designer's shop visit runs in parallel on the two units. On the P's
 * the receive routine has already returned when the away sign appears.
 * Its private counter spends 46 two-second ticks on the sign, even though
 * the visitor leaves the shop after about 22 seconds of that interval.
 * Touch only the saved limit in this call, then let the game finish the
 * visit, inventory commit and gift animation. No RTC or timer changes. */
typedef enum {
    PS_VISIT_PENDING, PS_VISIT_SHORTENED, PS_VISIT_UNKNOWN_CODE
} PsVisitResult;

static inline bool ps_visit_code(Emu *e, unsigned off, unsigned len, uint32_t expected)
{
    /* A single write to any 8 KiB page unmaps the direct pointer for the
     * entire 64 KiB block. Read the effective flash, including DLC pages
     * and pending overlay writes, exactly as the CPU sees it. */
    uint8_t code[48];
    if (!len || len>sizeof code || off>=e->dev.rom_size || len>e->dev.rom_size-off)
        return false;
    tc_rom_export(e,off,code,len);
    uint32_t h=2166136261u;
    for (unsigned i=0;i<len;i++) h=(h^code[i])*16777619u;
    return h==expected;
}
static inline PsVisitResult ps_visit_finish(Emu *e)
{
    if (!e->halted || e->pc!=0x025166bcu || e->dev.ps_unit ||
        e->dev.ttbr_reset!=0x02400000u || e->dev.rom_base!=0x02000000u ||
        e->dev.rom_size!=0x800000u ||
        e->flash_busy || e->flash_autoselect || e->ioram[0xb15] ||
        e->a0ram[0xdb3] || e->r[1]!=0xe58u || e->r[0]>=11 ||
        (e->sp&3) || e->sp<0x4000u || e->sp>A0RAM_MAX-24) return PS_VISIT_PENDING;
    uint32_t slots[6];
    memcpy(slots,e->a0ram+e->sp,sizeof slots);
    if (slots[0]!=e->r[0] || slots[1]!=46 || slots[2]!=0x0250f766u ||
        slots[4]!=0xe30u || slots[5]!=0x02501222u) return PS_VISIT_PENDING;
    /* Verify the loop (including its call and back edge), the complete
     * delay routine and the shop caller. Exclude surrounding UI code. */
    if (!ps_visit_code(e,0x50f75e,18,0x4d3bb95bu) ||
        !ps_visit_code(e,0x516696,46,0xb3c52afcu) ||
        !ps_visit_code(e,0x50121e,4,0xbd8977b6u)) return PS_VISIT_UNKNOWN_CODE;
    e->a0ram[e->sp+4]=11;
    return PS_VISIT_SHORTENED;
}
