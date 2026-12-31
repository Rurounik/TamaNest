// SPDX-License-Identifier: GPL-3.0-or-later
// The iD family creates temporary flash files even before it sends the
// first UART frame. Hold the old pages until both endpoints confirm.
// Emu, the eight small overlay slots and GRAM are checkpointed separately.
#pragma once
#include "tc.h"
typedef struct {
    uint8_t *old[1024];
    uint32_t lost;
    int (*erase)(Emu *,uint32_t);
    int (*evict)(Emu *);
    uint8_t *(*write)(Emu *,uint32_t);
    bool failed;
} IdPages;
static IdPages *id_pages;
static int id_erase(Emu *e,uint32_t base)
{
    if(base>=e->dev.rom_size || (base&65535)){id_pages->failed=true;return 0;}
    unsigned b=base>>16;
    e->pg_blk[b>>5]|=1u<<(b&31);
    for(unsigned k=b*8;k<b*8+8;k++){
        if(tc_pg_page[k]!=id_pages->old[k])heap_caps_free(tc_pg_page[k]);
        tc_pg_page[k]=NULL;
        e->pg_map[k]=0xff;
    }
    return 1;
}
static uint8_t *id_write(Emu *e,uint32_t base)
{
    if(base>=e->dev.rom_size || (base&(OVL_SIZE-1))){id_pages->failed=true;return NULL;}
    unsigned b=base>>16,k=base>>13;
    uint32_t mask=1u<<(b&31);
    bool fresh=!(e->pg_blk[b>>5]&mask);
    uint8_t kind=fresh?(e->rom_src[b]?0xfe:0xff):e->pg_map[k];
    uint8_t *pg=tc_pg_page[k];
    if(pg && pg!=id_pages->old[k])return pg;
    uint8_t *next=heap_caps_malloc(OVL_SIZE,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if(!next){id_pages->failed=true;return NULL;}
    if(kind<0xfe && pg)memcpy(next,pg,OVL_SIZE);
    else if(kind==0xfe && e->rom_src[b])memcpy(next,e->rom_src[b]+(k&7)*OVL_SIZE,OVL_SIZE);
    else memset(next,0xff,OVL_SIZE);
    if(fresh){
        e->pg_blk[b>>5]|=mask;
        memset(e->pg_map+b*8,kind,8);
    }
    tc_pg_page[k]=next;
    e->pg_map[k]=0;
    if(fresh)tc_blk_update(e,b);
    return next;
}
static void id_pages_begin(IdPages *pages,Emu *e)
{
    memcpy(pages->old,tc_pg_page,sizeof(pages->old));
    pages->lost=e->flash_lost_writes;pages->failed=false;
    pages->erase=tc_big_erase;pages->write=tc_pg_wptr;pages->evict=tc_ovl_evict;
    id_pages=pages;
    tc_big_erase=id_erase;tc_pg_wptr=id_write;
    tc_ovl_evict=NULL;
}
static bool id_pages_ok(const Emu *e)
{
    return id_pages && !id_pages->failed && e->flash_lost_writes==id_pages->lost;
}
static void id_pages_end(bool commit)
{
    for(unsigned k=0;k<1024;k++){
        uint8_t *old=id_pages->old[k];
        if(old==tc_pg_page[k])continue;
        if(commit)heap_caps_free(old);
        else{heap_caps_free(tc_pg_page[k]);tc_pg_page[k]=old;}
    }
    tc_big_erase=id_pages->erase;tc_pg_wptr=id_pages->write;tc_ovl_evict=id_pages->evict;
    id_pages=NULL;
}
