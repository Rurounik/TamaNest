// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "tamagezi.h"

/* Scene group and subscene on the checked English cartridge. Bit 7 of
 * the subscene changes on entry. Retain control across the countdown,
 * gameplay, result page and replay prompt, even on a static LCD. */
static inline bool tgz_minigame(const Tgz *m)
{
    const uint8_t *r=m->s.ram;
    unsigned scene=r[0x81]&127;
    unsigned page=r[0x82]&127;
    if (r[0x80]==0x84) {
        /* Keep Nest available on the building and game selectors. */
        if (scene==2) return page!=0 && page!=7;  /* Game Center */
        if (scene==3) return page!=0 && page!=4;  /* Kursaal */
    }
    return (r[0x80]==0x85 && scene==1 && page!=0) ||  /* multiplayer */
           (r[0x80]==0x8a && scene==1);               /* puzzle */
}

enum { TGZ_SCAN_US=1000000/64, TGZ_ACTIVE_LIMIT_US=12000 };

/* A late worker may execute at most one short interval of active play.
 * Keep the rest as wall time for the independent RTC divider. Move it
 * up to (never through) the next second. The real timer edge and ROM
 * ISR still deliver every minute, hour and day, in order. No extra key
 * scans, FIFO reads, animation steps or direct edits to pet timers. */
static inline int64_t tgz_pace(Tgz *m,int64_t *rtc_us,int64_t due,bool idle)
{
    if (idle) {
        /* The caller verified the dark WAI and bounds the run to the
         * next alarm. This is also the only uncapped sleep path. */
        due+=*rtc_us;
        *rtc_us=0;
        return due;
    }
    if (due>TGZ_ACTIVE_LIMIT_US) {
        *rtc_us+=due-TGZ_ACTIVE_LIMIT_US;
        due=TGZ_ACTIVE_LIMIT_US;
    }
    TgzState *s=&m->s;
    if (*rtc_us>=TGZ_SCAN_US && s->ticks<63 && !s->pending && !s->in_irq &&
        !(s->ram[0x92]&14)) {
        int64_t n=*rtc_us/TGZ_SCAN_US;
        if (n>63-s->ticks) n=63-s->ticks;
        s->ticks+=(uint8_t)n;
        *rtc_us-=n*TGZ_SCAN_US;
    }
    return due;
}
