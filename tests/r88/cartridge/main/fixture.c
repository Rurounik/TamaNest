// SPDX-License-Identifier: GPL-3.0-or-later
// No game data in the image. A private test supplies two disposable images.
#include "id_stream.h"
#include "ps_peer.h"
static IdStream stream;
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
static const char *TAG="R91-fixture";
static PcLink *irl_plus;
static Emu *s_emu,*s_emu_buf;
static uint8_t *s_date,id_kind;
static bool s_date_plus,s_emu_parked=true,s_present_on;
static bool s_emu_lent,s_bt_lent,s_snap_req,s_save_hold;
#include "plus_lcd_memory.inc"
static IdLink link88;
static IdPages pages;
static char input[2*ID_BIN+4],output[2*ID_BIN+4];
int tc_ir_avail(void){return id_avail(&link88);}
int tc_ir_in(void){return id_get(&link88);}
void tc_ir_out(uint8_t b){id_tx(&link88,b);}
void tc_irg_tx(int on,uint64_t c){abort();}
int tc_irg_rx_low(uint64_t c){return 0;}
uint64_t tc_irg_rx_next(uint64_t c){return 0;}
void app_main(void)
{
    ESP_ERROR_CHECK(uart_driver_install(UART_NUM_0,16384,0,0,NULL,0));
    const esp_partition_t *part=esp_partition_find_first(ESP_PARTITION_TYPE_DATA,ESP_PARTITION_SUBTYPE_ANY,"fixture");
    assert(part && part->size>=0xa00000);
    esp_partition_mmap_handle_t handle;
    const void *start=NULL;
    ESP_ERROR_CHECK(esp_partition_mmap(part,0,0xa00000,ESP_PARTITION_MMAP_DATA,&start,&handle));
    const uint8_t *rom=start,*src=rom+0x800000;
    if(memcmp(src,"R88I",4)){puts("TN EMPTY");return;}
    src+=4;
    uint32_t ctx;
    memcpy(&ctx,src,4);src+=4;
    Emu *e=heap_caps_calloc(1,sizeof(Emu),MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
    uint16_t (*gram)[128]=heap_caps_malloc(32768,MALLOC_CAP_SPIRAM);
    uint8_t *ovl=heap_caps_malloc(OVL_SIZE*OVL_SLOTS,MALLOC_CAP_SPIRAM);
    assert(e && gram && ovl);
    if(ctx==0x2bc || ctx==0x2b8)tc_profile_id(&e->dev,ctx==0x2b8);
    else tc_profile_idl(&e->dev);
    tc_cyc_word=1;tc_hle_mode=1;
    tc_init(e,rom,gram,ovl,OVL_SLOTS);
    const bool ps=ctx==0xdb3;
    tc_ir_setup(ps?ctx:0,ps?0:0x84000+ctx);tc_ir_quiet=1;
#define TAKE(x) memcpy(&e->x,src,sizeof(e->x));src+=sizeof(e->x);
    PLUS_STATE(TAKE)
#undef TAKE
    memcpy(gram,src,32768);src+=32768;
    memcpy(ovl,src,OVL_SIZE*OVL_SLOTS);src+=OVL_SIZE*OVL_SLOTS;
    if(ps)for(int i=0;i<128;i++){
        tc_blk_update(e,i);
        if((e->pg_blk[i>>5]>>(i&31))&1u)for(int j=8*i;j<8*i+8;j++)if(e->pg_map[j]<0xfe){
            assert(src+OVL_SIZE<=rom+0xa00000);
            tc_pg_page[j]=heap_caps_malloc(OVL_SIZE,MALLOC_CAP_SPIRAM);
            assert(tc_pg_page[j]);
            memcpy(tc_pg_page[j],src,OVL_SIZE);src+=OVL_SIZE;
        }
    }
    assert(!memcmp(src,"END!",4) && e->ovl.n<=OVL_SLOTS && id_armed(e));
    char mode=ps?ps_peer_wait_mode(e):id_wait_mode(e,mem_read32(e,e->dev.ttbr_reset));
    assert(mode && esp_ptr_internal(e));
    id_kind=(ctx==0x2bc || ctx==0x2b8)?2:3;
    s_emu=s_emu_buf=e;
    s_date=e->dstram+0x16f;
    e->fw_ptr=e->a0ram+8;e->fw_len=0;
    colour_reserve();
    e=s_emu;
    assert(colour_external && e==s_emu_buf && esp_ptr_external_ram(e));
    assert(e->fw_ptr==e->a0ram+8 && s_date==e->dstram+0x16f);
    id_pages_begin(&pages,e);
    id_reset(&link88,e);
    printf("TN READY %c\n",mode);
    for(;;){
        int n=0;
        do{
            assert(n<2*ID_BIN+2);
            int len=uart_read_bytes(UART_NUM_0,input+n,1,pdMS_TO_TICKS(120000));
            assert(len>0);n+=len;
        }while(input[n-1]!='\n');
        --n;
        if(n==1 && *input=='K')break;
        if(*input=='Z'){
            assert(n&1);n/=2;
            for(int j=0;j<n;j++){
                int hi=id_hex(input[1+2*j]),lo=id_hex(input[2+2*j]);
                assert(hi>=0 && lo>=0);input[j]=(char)(16*hi+lo);
            }
        }
        int r=is_begin(&stream,&link88,input,n);
        for(;;){
            if(r==-1)printf("TN ERROR %u %u\n",link88.turn,link88.tick);
            assert(r!=-1 && id_pages_ok(e));
            if(r>0 && stream.binary){
                const char *hex="0123456789abcdef";
                output[0]='Z';
                for(int i=0;i<r;i++){
                    output[2*i+1]=hex[stream.buf[i]>>4];
                    output[2*i+2]=hex[stream.buf[i]&15];
                }
                output[2*r+1]=0;printf("TN TX %s\n",output);
            }else if(r>0)printf("TN TX %.*s\n",r,link88.msg);
            if(!r)break;
            r=is_step(&stream,&link88);
        }
        puts("TN WAIT");
    }
    assert(link88.closed && stream.stage==IS_DONE && id_pages_ok(e));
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
    printf("TN DONE %u %u\n",changes,link88.turn);
}
