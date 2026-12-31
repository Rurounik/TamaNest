// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "tc.h"
#include "t18_wifi.h"

// Inspect the live IR request in the six M!X editions. Its two work-buffer
// pointers move with the request (the request offset can change between builds).
// The download listener is service 2, never a peer. No ROM writes.
static inline char mix_wifi_activity(const Emu *e)
{
    if(!tc_mix_ir_enabled(e))return 0;
    for(unsigned off=0x3380;off<=0x3680;off+=4){
        const uint8_t *d=e->a0ram+off;
        if(d[0] || d[1]!=2 || d[2]!=1 || d[3]<2 || d[3]>7)continue;
        uint32_t a,b;
        memcpy(&a,d-12,4);
        memcpy(&b,d-8,4);
        if(a!=off-0x24c || b!=off-0x12c)continue;
        if(d[3]==3 && d[45]==12)return 's';
        if(!(e->ioram[0xe14]&0x20))return 0;
        return "pgrm\0f"[d[3]-2];
    }
    return 0;
}

void tg18_link_ir_out(uint8_t byte);
int tg18_link_ir_in(uint8_t *byte);
static inline bool mix_wifi_run(Emu *e,uint8_t keys)
{
    if(e->btn_mask!=keys)periph_buttons(e,keys);
    uint32_t hz=e->cmu.mclk_hz?e->cmu.mclk_hz:e->dev.osc3_hz;
    tc_run(e,e->cycles+hz/1000);
    periph_rtc_ms(e);
    return !e->stopped;
}
