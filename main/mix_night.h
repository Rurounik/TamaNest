// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

/* Known M!X games refresh the room for ~7 s when the 0..1200 counter
 * wraps, even in bed. Observe the transition on the emulator task. Only
 * the panel is held dark. The ROM, alarms and its LCD keep running. */
typedef struct {
    uint64_t until_ns;
    uint16_t care;
    uint8_t stage;
    bool armed, hidden;
} MixNight;

static inline unsigned mix_call_counter(const Emu *e, const MixPet *m)
{
    const uint8_t *p=e->a0ram+m->seconds+4;
    return p[0]+256u*p[1];
}

static inline bool mix_night_step(MixNight *n, Emu *e, const MixPet *m,
                                   uint64_t ns, bool lit, bool idle)
{
    if (lit && !n->armed && !n->hidden) return false;
    if (!idle || !m) goto clear;
    const unsigned counter=mix_call_counter(e,m);
    if (!lit && counter!=1200 && !(n->armed && !counter)) goto clear;
    const uint8_t *p=e->a0ram+m->param;
    if (e->a0ram[m->sleep]!=4 || !mix_pet_valid(e,m) || p[0x52]<2 ||
        !mix_room(e,m) || tc_mix_ir_enabled(e) || periph_tone_hz(e)) goto clear;
    if (!lit && counter==1200) {
        *n=(MixNight){.armed=true,.stage=p[0x52],.care=p[0x0c]};
        return true;
    }
    if (p[0x52]!=n->stage || p[0x0c]!=n->care) goto clear;
    if (n->armed && !counter) {
        if (!lit) return true;
        n->armed=false;
        n->hidden=true;
        n->until_ns=ns+8000000000ULL;
    }
    if (n->hidden && lit && counter<8 && ns<n->until_ns) return true;
clear:
    *n=(MixNight){0};
    return false;
}

/* A real key during the refresh should reveal the room once, without
 * selecting an icon on the already-running guest LCD. */
static inline bool mix_night_press(MixNight *n, uint8_t keys)
{
    if (!keys || !n->hidden) return false;
    *n=(MixNight){0};
    return true;
}
