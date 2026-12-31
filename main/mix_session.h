// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "mix_wifi.h"
#include "id_pages.h"

// MIX_SLOTS is only half of the pool. The other half is the upper 32 KiB
// of guest RAM and has no individual sector pointers. Checkpoint both.
typedef struct {
    Emu cpu;
    uint8_t pool[OVL_SLOTS*OVL_SIZE];
    uint16_t gram[GRAM_H][GRAM_W];
} MixCheckpoint;

static int mix_wifi_evict(Emu *e)
{
    for(int i=0;i<MIX_SLOTS;i++){
        uint32_t base=e->ovl.base[i];
        if(base==UINT32_MAX)continue;
        uint8_t *pg=id_write(e,base);
        if(!pg)return 0;
        memcpy(pg,e->ovl.mem[i],OVL_SIZE);
        tc_ovl_free(e,i);
        return 1;
    }
    return 0;
}

static Emu *mix_online_cpu;
static bool mix_online_tick(uint8_t keys)
{
    return mix_wifi_run(mix_online_cpu,keys) && id_pages_ok(mix_online_cpu);
}
static void mix_checkpoint(Emu *e,MixCheckpoint *save,IdPages *pages)
{
    memcpy(&save->cpu,e,sizeof(*e));
    memcpy(save->pool,e->ovl.mem[0],sizeof save->pool);
    memcpy(save->gram,e->lcd.gram,sizeof save->gram);
    id_pages_begin(pages,e);
    tc_ovl_evict=mix_wifi_evict;
    mix_online_cpu=e;
    tc_mix_reply_pending=false;
    tc_mix_tx=tg18_link_ir_out;
    tc_mix_rx=tg18_link_ir_in;
}
static void mix_finish(MixCheckpoint *save,bool commit)
{
    Emu *e=mix_online_cpu;
    tc_mix_tx=NULL;
    tc_mix_rx=NULL;
    id_pages_end(commit);
    if(!commit){
        memcpy(e,&save->cpu,sizeof(*e));
        memcpy(e->ovl.mem[0],save->pool,sizeof save->pool);
        memcpy(e->lcd.gram,save->gram,sizeof save->gram);
    }
    mix_online_cpu=NULL;
}
