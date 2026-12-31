// SPDX-License-Identifier: GPL-3.0-or-later
// No game data in the image. A private test supplies 2 to 4 disposable images.
#include "ps_wire.h"
#include "id_wire.h"
#include "state.h"
#include "driver/uart.h"
#include "esp_partition.h"
#include "esp_heap_caps.h"
#include "esp_memory_utils.h"
#include <assert.h>
#include <stdio.h>
#include "id_pages.h"
#include "esp_log.h"
#include "plus_wire.h"

// Exercise the production memory handoff, including pointers into guest RAM.
// Both private cartridges start and resume in internal memory.
#define TN_ID_TASK 1
static const char *TAG="R92-fixture";
static PcLink *irl_plus;
static Emu *s_emu,*s_emu_buf;
static uint8_t *s_date,id_kind;
static bool s_date_plus,s_emu_parked=true,s_present_on;
static bool s_emu_lent,s_bt_lent,s_snap_req,s_save_hold;
#include "plus_lcd_memory.inc"
static PsLink *link92;
static IdPages pages;
static char input[2*PS_MSG+4],output[2*PS_MSG+4];
int tc_ir_avail(void){return ps_avail(link92);}
int tc_ir_in(void){return ps_get(link92);}
void tc_ir_out(uint8_t b){ps_tx(link92,b);}
void tc_irg_tx(int on,uint64_t c){abort();}
int tc_irg_rx_low(uint64_t c){return 0;}
uint64_t tc_irg_rx_next(uint64_t c){return 0;}
void app_main(void)
{
    ESP_ERROR_CHECK(uart_driver_install(UART_NUM_0,16384,0,0,NULL,0));
    const esp_partition_t *part=esp_partition_find_first(ESP_PARTITION_TYPE_DATA,ESP_PARTITION_SUBTYPE_ANY,"fixture");
    assert(part && part->size>=0x840000);
    esp_partition_mmap_handle_t handle;
    const void *start=NULL;
    ESP_ERROR_CHECK(esp_partition_mmap(part,0,0x840000,ESP_PARTITION_MMAP_DATA,&start,&handle));
    const uint8_t *rom=start,*src=rom+0x800000;
    if(memcmp(src,"R92P",4)){puts("TN EMPTY");return;}
    src+=4;
    link92=heap_caps_calloc(1,sizeof *link92,MALLOC_CAP_SPIRAM);
    assert(link92);
    Emu *e=heap_caps_calloc(1,sizeof(Emu),MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
    uint16_t (*gram)[128]=heap_caps_malloc(32768,MALLOC_CAP_SPIRAM);
    uint8_t *ovl=heap_caps_malloc(OVL_SIZE*OVL_SLOTS,MALLOC_CAP_SPIRAM);
    assert(e && gram && ovl);
    tc_profile_idl(&e->dev);
    tc_cyc_word=1;tc_hle_mode=1;
    tc_init(e,rom,gram,ovl,OVL_SLOTS);
    tc_ir_setup(0xdb3,0);tc_ir_quiet=1;
#define TAKE(x) memcpy(&e->x,src,sizeof(e->x));src+=sizeof(e->x);
    PLUS_STATE(TAKE)
#undef TAKE
    memcpy(gram,src,32768);src+=32768;
    memcpy(ovl,src,OVL_SIZE*OVL_SLOTS);src+=OVL_SIZE*OVL_SLOTS;
    for(int i=0;i<128;i++){
        tc_blk_update(e,i);
        if((e->pg_blk[i>>5]>>(i&31))&1u)for(int j=8*i;j<8*i+8;j++)if(e->pg_map[j]<0xfe){
            assert(src+OVL_SIZE<=rom+0x840000);
            tc_pg_page[j]=heap_caps_malloc(OVL_SIZE,MALLOC_CAP_SPIRAM);
            assert(tc_pg_page[j]);
            memcpy(tc_pg_page[j],src,OVL_SIZE);src+=OVL_SIZE;
        }
    }
    assert(!memcmp(src,"END!",4) && e->ovl.n<=OVL_SLOTS);
    char mode=ps_wait_mode(e);
    assert(mode && esp_ptr_internal(e));
    id_kind=5;
    s_emu=s_emu_buf=e;
    s_date=e->dstram+0x16f;
    e->fw_ptr=e->a0ram+8;e->fw_len=0;
    colour_reserve();
    e=s_emu;
    assert(colour_external && e==s_emu_buf && esp_ptr_external_ram(e));
    assert(e->fw_ptr==e->a0ram+8 && s_date==e->dstram+0x16f);
    id_pages_begin(&pages,e);
    link92->e=e;
    printf("TN READY %c\n",mode);
    for(;;){
        int n=0;
        do{
            assert(n<2*PS_MSG+2);
            int len=uart_read_bytes(UART_NUM_0,input+n,1,pdMS_TO_TICKS(120000));
            assert(len>0);n+=len;
        }while(input[n-1]!='\n');
        --n;
        if(n==1 && *input=='K')break;
        int r;
        if(*input=='Z'){
            assert(n&1);n/=2;
            for(int j=0;j<n;j++){
                int hi=id_hex(input[1+2*j]),lo=id_hex(input[2+2*j]);
                assert(hi>=0 && lo>=0);link92->msg[j]=(uint8_t)(16*hi+lo);
            }
            r=ps_input(link92,n);
        }else{
            assert(n==3 && input[0]=='S');
            r=ps_start(link92,input[1]-'0',input[2]-'0');
        }
        for(;;){
            if(r==-1)printf("TN ERROR %u %u\n",link92->stage,link92->tick);
            assert(r!=-1 && id_pages_ok(e));
            if(r>1){
                const char *hex="0123456789abcdef";
                output[0]='Z';
                for(int i=0;i<r;i++){
                    output[2*i+1]=hex[link92->msg[i]>>4];
                    output[2*i+2]=hex[link92->msg[i]&15];
                }
                output[2*r+1]=0;printf("TN TX %s\n",output);
            }else if(r>0)printf("TN TX %.*s\n",r,link92->msg);
            if(!r)break;
            r=ps_step(link92);
        }
        puts("TN WAIT");
    }
    assert(link92->closed && link92->stage==PS_CLOSED && e->pc==0x025166bc && id_pages_ok(e));
    tc_ir_off();
    id_pages_end(true);
    colour_restore();
    e=s_emu;
    assert(!colour_external && e==s_emu_buf && esp_ptr_internal(e));
    assert(s_date==e->dstram+0x16f && e->lcd.gram==gram && e->ovl.mem[0]==ovl);
    id_pages_begin(&pages,e);
    uint64_t writes=e->lcd_writes;
    unsigned changes=0;
    for(int ms=0;ms<7500;ms++){
        assert(!tc_run(e,e->cycles+e->cmu.mclk_hz/1000+1));
        periph_rtc_ms(e);
        if(e->lcd_writes!=writes){changes++;writes=e->lcd_writes;}
    }
    assert(!e->stopped && changes>2 && id_pages_ok(e));
    id_pages_end(true);
    printf("TN DONE %u %u\n",changes,link92->requests);
}
