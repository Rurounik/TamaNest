// SPDX-License-Identifier: GPL-3.0-or-later
// Private offline M!X cartridge. Field order matches the R86 host exporter.
// The repository and the CI artifact contain neither ROM nor saved game.
#include <assert.h>
#include "esp_heap_caps.h"
#include "esp_memory_utils.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "mix_session.h"
#include "../../../r86/cartridge/main/state.h"

int tc_ir_avail(void){return 0;}
int tc_ir_in(void){return -1;}
void tc_ir_out(uint8_t b){abort();}
void tc_irg_tx(int on,uint64_t c){abort();}
int tc_irg_rx_low(uint64_t c){return 0;}
uint64_t tc_irg_rx_next(uint64_t c){return 0;}
static const char *TAG="mix-test";
static void *irl_plus;
static bool s_date_plus,s_emu_parked=true,s_present_on;
static bool s_emu_lent,s_bt_lent,s_snap_req,s_save_hold;
static Emu *s_emu,*s_emu_buf;
static uint8_t *s_date;
#define TN_ID_TASK 1
static uint8_t id_kind;
#include "plus_lcd_memory.inc"
static MixCheckpoint *backup;
static IdPages *pages;
static void *alloc_ext(size_t n){
    void *p=heap_caps_calloc(1,n,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    assert(p);
    return p;
}
char fixture_mix_open(const uint8_t *rom,const uint8_t *src,T18Wifi *w)
{
    const uint8_t *end=src+0x200000;
    src+=4;
    Emu *e=heap_caps_calloc(1,sizeof(Emu),MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
    assert(e);
    tc_profile_mix(&e->dev);tc_cyc_word=1;tc_hle_mode=1;
    uint16_t (*gram)[GRAM_W]=alloc_ext(32768);
    uint8_t *pool=alloc_ext(OVL_SIZE*OVL_SLOTS);
    tc_init(e,rom,gram,pool,OVL_SLOTS);
#define TAKE(x) memcpy(&e->x,src,sizeof(e->x));src+=sizeof(e->x);
    PLUS_STATE(TAKE)
#undef TAKE
    assert(e->ovl.n>=0 && e->ovl.n<=MIX_SLOTS);
    memcpy(gram,src,32768);src+=32768;
    memcpy(pool,src,OVL_SIZE*OVL_SLOTS);src+=OVL_SIZE*OVL_SLOTS;
    for(int i=0;i<1024;i++){
        assert(src<end);
        if(!*src++)continue;
        assert(end-src>=OVL_SIZE);
        tc_pg_page[i]=alloc_ext(OVL_SIZE);
        memcpy(tc_pg_page[i],src,OVL_SIZE);
        src+=OVL_SIZE;
    }
    assert(end-src>=4 && !memcmp(src,"END!",4));
    for(int i=0;i<128;i++)tc_blk_update(e,i);
    s_emu=s_emu_buf=e;
    s_date=e->a0ram;
    colour_reserve();
    assert(colour_external && esp_ptr_external_ram(s_emu) && s_date==s_emu->a0ram);
    w->activity=mix_wifi_activity(s_emu);
    assert(w->activity);
    w->mix_tick=mix_online_tick;
    backup=alloc_ext(sizeof(*backup));
    pages=alloc_ext(sizeof(*pages));
    mix_checkpoint(s_emu,backup,pages);
    return w->activity;
}
void fixture_mix_end(char activity,bool keep)
{
    assert(id_pages_ok(s_emu));
    mix_finish(backup,keep);
    if(!keep){
        assert(activity==mix_wifi_activity(s_emu));
        assert(!memcmp(s_emu,&backup->cpu,sizeof(*s_emu)));
        assert(!memcmp(s_emu->ovl.mem[0],backup->pool,sizeof backup->pool));
        assert(!memcmp(s_emu->lcd.gram,backup->gram,sizeof backup->gram));
        assert(!memcmp(tc_pg_page,pages->old,sizeof pages->old));
    }
    colour_restore();
    assert(!colour_external && s_date==s_emu->a0ram);
    assert(!id_pages && !tc_mix_tx && !tc_mix_rx);
    // Stand in for the firmware page store while the game resumes.
    id_pages_begin(pages,s_emu);
    tc_ovl_evict=mix_wifi_evict;
    for(int i=0;i<1500;i++)assert(mix_wifi_run(s_emu,0));
    assert(id_pages_ok(s_emu));
    id_pages_end(true);
    assert(!s_emu->flash_lost_writes && heap_caps_check_integrity_all(true));
}
