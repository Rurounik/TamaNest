// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "mix_event.h"
#include "color_rtc.h"

// P's, 4U and 4U+ have different sleep PCs and the same S1C33 RTC. It
// interrupts once per second. Pet minutes, clock minutes and repeat calls
// have independent phases. Ask the ROM which interrupt leaves the room.
#define PS_HALT_HZ 16384u
#define PS_SETTLE_NS 250000000LL
static inline bool color_sleep_quiet(Emu *e, ColorRtc kind)
{
    const unsigned comm=kind==COLOR_RTC_4U?0xf8c:kind==COLOR_RTC_4UP?0xe84:0xdb3;
    return !(e->lcd.disp_on && e->lcd.sleep_out) && !e->a0ram[comm] &&
           !e->ioram[0xb15] && !(e->ioram[0x277]&8) && !periph_tone_hz(e);
}
// At a HALT the PC identifies the exact room loop. During the short
// replay after waking, keep the same profile through the IRQ handler.
static inline bool ps_sleep_quiet(Emu *e)
{
    return color_sleep_quiet(e,!e->dev.nfc_pn512?COLOR_RTC_PS:
                             e->pc==0x0240acfc?COLOR_RTC_4U:COLOR_RTC_4UP);
}
static bool ps_event_ready(Emu *e)
{
    return e && e->dev.ttbr_reset==0x02400000 && !e->dev.ps_unit &&
           (e->dev.nfc_pn512 ? (e->pc==0x0240acfc || e->pc==0x0240adc0) : e->pc==0x0240bccc) &&
           e->cmu.mclk_hz==PS_HALT_HZ &&
           (e->ioram[0x1904]&13)==5 && (e->ioram[0x277]&4) &&
           !(e->ioram[0x1908]&2) && !(e->ioram[0x190c]&1) && e->rtc_cyc<1000 &&
           !e->flash_state && !e->flash_autoselect &&
           e->cycles==e->last_tick && ps_sleep_quiet(e) && mix_sleep_halted(e);
}

// Round the first distance up to the first low-speed cycle at the edge.
// Later edges are exactly 16384 cycles apart. Account for that same
// fraction on return, including a press just after a second boundary.
static inline int64_t ps_first_edge(int64_t phase)
{
    return ((MIX_SECOND_NS-phase)*PS_HALT_HZ+MIX_SECOND_NS-1)/MIX_SECOND_NS;
}
static inline int64_t ps_elapsed_ns(int64_t phase,unsigned ticks)
{
    return ps_first_edge(phase)*MIX_SECOND_NS/PS_HALT_HZ+
           ((int64_t)ticks-1)*MIX_SECOND_NS+PS_SETTLE_NS;
}

// A dry run uses private RAM, an isolated pixel plane and a read-only
// cartridge. The core blocks external effects (including the live IR
// receive queue). An unfamiliar I/O write ends the preview BEFORE the
// corresponding second. Never mask an alert or replace a ROM counter.
static __attribute__((noinline)) unsigned ps_event_run(MixPreview *b,Emu *live,
                                         uint64_t gns,unsigned limit,MixStop stop)
{
    b->ticks=b->redraws=0;
    if(!limit || limit>MIX_EVENT_LIMIT || tc_mix_probe || tc_pc_hook ||
       !ps_event_ready(live) || !periph_rtc_get(live))return 0;
    ColorRtc kind=color_rtc_kind(live,mem_read32(live,0x02400000));
    if(!kind || (kind==COLOR_RTC_4U && live->pc!=0x0240acfc) ||
       (kind==COLOR_RTC_4UP && live->pc!=0x0240adc0))return 0;
    Emu *e=&b->cpu;
    memcpy(e,live,sizeof *e);
    _Static_assert(sizeof b->pool>=GRAM_H*GRAM_W*sizeof(uint16_t),"P's private display");
    e->lcd.gram=(uint16_t (*)[GRAM_W])b->pool;
    e->fw_len=0;
    e->fw_lo=UINT32_MAX;
    b->prof=tc_prof;
    uint32_t sleeps=tc_sleeps, idle=tc_idle_events;
    tc_mix_probe=e;
    unsigned done=0;
    uint64_t step=ps_first_edge(e->rtc_cyc*1000000LL+(gns%1000000));
    while(done<limit){
        if(stop && !(done&7) && stop())break;
        tc_run(e,e->cycles+step);
        if(!ps_event_ready(e))break;
        e->rtc_cyc=999;
        periph_rtc_ms(e);
        b->ticks++;
        // A quarter of one RTC period bounds the work even if a modified
        // handler never returns. Advance only fully silent HALT intervals.
        uint64_t end=e->cycles+PS_HALT_HZ/4;
        tc_run(e,end);
        if(!ps_event_ready(e) || e->pc!=live->pc || e->cycles!=end)break;
        e->rtc_cyc=250;
        step=PS_HALT_HZ*3/4;
        done++;
    }
    tc_mix_probe=NULL;
    tc_prof=b->prof;
    tc_sleeps=sleeps;
    tc_idle_events=idle;
    return done;
}

static unsigned ps_event_apply(Emu *live,MixPreview *b,uint64_t gns,
                               unsigned verified,int64_t *remaining)
{
    int64_t phase=live->rtc_cyc*1000000LL+(gns%1000000);
    int64_t first=ps_elapsed_ns(phase,1);
    if(*remaining<first || !verified)return 0;
    unsigned n=1+(unsigned)((*remaining-first)/MIX_SECOND_NS);
    if(n>verified)n=verified;
    // Re-run from the unmodified state. The original preview may include
    // the start of a real alert, or be ahead of a physical button.
    if(ps_event_run(b,live,gns,n,NULL)!=n)return 0;
    b->cpu.lcd.gram=live->lcd.gram;
    b->cpu.fw_ptr=NULL;
    b->cpu.fw_len=0;
    b->cpu.fw_lo=UINT32_MAX;
    memcpy(live,&b->cpu,sizeof *live);
    *remaining-=ps_elapsed_ns(phase,n);
    return n;
}

// Every 1201st count, the room can redraw for 7 to 9 seconds without
// signalling the owner. Keep running the full display routine, including
// its own counter reset and any real calls. Suppress only panel power.
// The worker checks the stock code hash before enabling this filter.
static bool ps_refresh_step(MixNight *n,Emu *e,uint64_t ns,bool lit,bool idle,ColorRtc kind)
{
    if(!idle)goto clear;
    const uint8_t *p=e->a0ram;
    const bool u4=kind==COLOR_RTC_4U || kind==COLOR_RTC_4UP;
    const unsigned hun=!u4?0x12ac:kind==COLOR_RTC_4U?0x12a9:0x11a1;
    const unsigned phase=!u4?0x1456:kind==COLOR_RTC_4U?0x151a:0x1426;
    const unsigned comm=!u4?0xdb3:kind==COLOR_RTC_4U?0xf8c:0xe84;
    const unsigned count=p[phase+4]+256u*p[phase+5];
    if(!n->hidden && !n->armed && (lit || count!=1200))return false;
    const uint8_t stage=p[hun+(u4?0x41:0x32)], mood=p[hun+(u4?7:8)];
    if(stage<2 || stage>4 || !p[hun] || !mood ||
       p[hun+(u4?12:13)] || p[hun+(u4?23:24)] || p[comm] ||
       // The 4U talks to its own PN512 during a quiet redraw. Keep
       // emulating that UART. Only the physical screen can stay dark.
       (!u4 && e->ioram[0xb15]) ||
       periph_tone_hz(e))goto clear;
    const uint16_t care=p[hun]*256u+mood;
    if(!lit && count==1200 && ps_event_ready(e)){
        *n=(MixNight){.armed=true,.stage=stage,.care=care};
        return true;
    }
    if(n->stage!=stage || n->care!=care)goto clear;
    // 4U resets the counter just BEFORE DISPON. P's shows 1201.
    const unsigned rollover=u4?0:1201;
    if(n->armed && (count==1200 || count==rollover)){
        if(!lit)return true;
        if(count!=rollover)goto clear;
        // DISPON precedes the short room timeout by one slow-clock
        // slice. Cover that edge only, then require the exact timeout.
        if(!p[phase-1]){
            if(!n->until_ns)n->until_ns=ns+30000000;
            if(ns<n->until_ns)return true;
        }
        if(p[phase-1]!=25)goto clear;
        n->armed=false;
        n->hidden=true;
        n->until_ns=ns+(u4?8000000000ULL:10000000000ULL);
    }
    if(n->hidden && lit && ns<n->until_ns)return true;
clear:
    *n=(MixNight){0};
    return false;
}

static inline bool ps_refresh_press(MixNight *n,uint8_t keys)
{
    // During the short timeout handshake the virtual LCD may already
    // be on. The first tap should still wake only the physical panel.
    if(!keys || (!n->hidden && !(n->armed && n->until_ns)))return false;
    *n=(MixNight){0};
    return true;
}
