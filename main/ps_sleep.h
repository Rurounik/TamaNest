// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "mix_event.h"
#include "color_rtc.h"

// These S1C33 families share the RTC but use two HALT frequencies. It
// interrupts once per second. Pet minutes, clock minutes and repeat calls
// have independent phases. Ask the ROM which interrupt leaves the room.
// v040 has three builds with a shared reset vector. Only accept their
// final HALT, never the earlier one before CMU reconfiguration.
static inline bool color_stable_halt(const Emu *e,ColorRtc kind)
{
    return e->cmu.mclk_hz==(kind>=COLOR_RTC_PLUS ? 32768u : 16384u) &&
        (e->pc==color_clocks[kind].halt ||
          (kind==COLOR_RTC_PLUS && (e->pc==0xc37b10 || e->pc==0xc37b12)));
}
#define PS_SETTLE_NS 250000000LL
static inline bool color_comm_idle(Emu *e,ColorRtc kind)
{
    if(kind>=COLOR_RTC_PLUS)return tc_ir_gpio_idle(e);
    if(kind>=COLOR_RTC_ID)return tc_ir_uart_idle(e);
    const unsigned comm=kind==COLOR_RTC_4U?0xf8c:kind==COLOR_RTC_4UP?0xe84:0xdb3;
    return !e->a0ram[comm];
}
static inline bool color_sleep_quiet(Emu *e, ColorRtc kind)
{
    return !(e->lcd.disp_on && e->lcd.sleep_out) && !e->ioram[0xb15] &&
           !(e->ioram[0x277]&8) && !periph_tone_hz(e) && color_comm_idle(e,kind);
}
// The ROM and device have been identified on the live instance. Never
// look up a reset vector or touch external devices from the preview.
static bool color_event_ready(Emu *e,ColorRtc kind)
{
    return kind && color_stable_halt(e,kind) &&
           (e->ioram[0x1904]&13)==5 && (e->ioram[0x277]&4) &&
           !(e->ioram[0x1908]&2) && !(e->ioram[0x190c]&1) && e->rtc_cyc<1000 &&
           !e->flash_state && !e->flash_autoselect && e->cycles==e->last_tick &&
           color_sleep_quiet(e,kind) && mix_sleep_halted(e);
}
static bool ps_event_ready(Emu *e)
{
    if(!e || e->flash_busy || e->flash_autoselect || e->flash_state ||
       !e->halt_hard || !e->halted || e->dev.ps_unit)return false;
    return color_event_ready(e,color_rtc_kind(e,mem_read32(e,e->dev.ttbr_reset)));
}

// Round the first distance up to the first low-speed cycle at the edge.
// Later edges are 16384 or 32768 cycles apart. Account for that same
// fraction on return, including a press just after a second boundary.
static inline int64_t ps_first_edge(int64_t phase,uint32_t hz)
{
    return ((MIX_SECOND_NS-phase)*hz+MIX_SECOND_NS-1)/MIX_SECOND_NS;
}
static inline int64_t ps_elapsed_ns(int64_t phase,unsigned ticks,uint32_t hz)
{
    return ps_first_edge(phase,hz)*MIX_SECOND_NS/hz+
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
    ColorRtc kind=color_rtc_kind(live,mem_read32(live,live->dev.ttbr_reset));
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
    const uint32_t hz=e->cmu.mclk_hz;
    uint64_t step=ps_first_edge(e->rtc_cyc*1000000LL+(gns%1000000),hz);
    while(done<limit){
        if(stop && !(done&7) && stop())break;
        tc_run(e,e->cycles+step);
        if(!color_event_ready(e,kind))break;
        e->rtc_cyc=999;
        periph_rtc_ms(e);
        b->ticks++;
        // A quarter of one RTC period bounds the work even if a modified
        // handler never returns. Advance only fully silent HALT intervals.
        uint64_t end=e->cycles+hz/4;
        tc_run(e,end);
        if(!color_event_ready(e,kind) || e->pc!=live->pc || e->cycles!=end)break;
        e->rtc_cyc=250;
        step=hz*3/4;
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
    if(!verified)return 0;
    const uint32_t hz=live->cmu.mclk_hz;
    if(hz!=16384 && hz!=32768)return 0;
    int64_t first=ps_elapsed_ns(phase,1,hz);
    if(*remaining<first)return 0;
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
    *remaining-=ps_elapsed_ns(phase,n,hz);
    return n;
}

// On the 1201st count (3601st on Plus/Hexa), the room can redraw without
// signalling the owner. Keep running the full display routine, including
// its own counter reset and any real calls. Suppress only panel power.
// The worker checks the stock code hash before enabling this filter.
static bool ps_refresh_step(MixNight *n,Emu *e,uint64_t ns,bool lit,bool idle,ColorRtc kind)
{
    if(!idle)goto clear;
    if(!kind || kind>=COLOR_RTC_COUNT)goto clear;
    const bool id=kind>=COLOR_RTC_ID;
    const uint8_t *p=id?e->dstram:e->a0ram;
    const bool u4=kind==COLOR_RTC_4U || kind==COLOR_RTC_4UP;
    const unsigned hun=color_clocks[kind].hunger,phase=color_clocks[kind].phase;
    const unsigned count=p[phase+4]+256u*p[phase+5];
    const unsigned period=kind>=COLOR_RTC_PLUS?3600:1200;
    if(!n->hidden && !n->armed && (lit || count!=period))return false;
    const unsigned delta=id?(hun==0x201?0x31:0x2d):(u4?0x41:0x32);
    const uint8_t stage=p[hun+delta], mood=p[hun+(id||u4?7:8)];
    // The fifth stage is a playable elder on Plus Color and Hexagontchi.
    if(stage<2 || stage>(kind>=COLOR_RTC_PLUS ? 5 : 4) || !p[hun] || !mood ||
       p[hun+(id||u4?12:13)] || p[hun+(id||u4?23:24)] ||
       !color_comm_idle(e,kind) || (id && (e->ioram[0x277]&8)) ||
       // The 4U talks to its own PN512 during a quiet redraw. Keep
       // emulating that UART. Only the physical screen can stay dark.
       (!u4 && e->ioram[0xb15]) ||
       periph_tone_hz(e))goto clear;
    const uint16_t care=p[hun]*256u+mood;
    if(!lit && count==period && color_event_ready(e,kind)){
        *n=(MixNight){.armed=true,.stage=stage,.care=care};
        return true;
    }
    if(n->stage!=stage || n->care!=care)goto clear;
    // 4U resets the counter just BEFORE DISPON. P's shows 1201.
    const unsigned rollover=u4?0:period+1;
    if(n->armed && (count==period || count==rollover)){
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
    if(n->hidden && lit){
        if(ns<n->until_ns)return true;
        // The October v040 LCD shutdown crosses this boundary by
        // different amounts depending on the pet. Hold only its last
        // count and terminal timeout. One RTC period is the hard limit
        // even if the guest stalls. All event guards above still apply.
        if(kind==COLOR_RTC_PLUS && p[phase-1]==31 && count==7 &&
           ns-n->until_ns<(uint64_t)MIX_SECOND_NS)return true;
    }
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
