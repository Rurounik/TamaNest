// SPDX-License-Identifier: GPL-3.0-or-later
// Two independent S3s. This image is always built with an empty fixture slot.
#include "plus_wire.h"
#include "id_wire.h"
#include "state.h"
#include "driver/uart.h"
#include "esp_partition.h"
#include "esp_heap_caps.h"
#include "esp_memory_utils.h"
#include "esp_log.h"
#include <assert.h>
#include <stdio.h>
#include "id_pages.h"
static IdPages pages;

// Exercise the shared room memory transition with a real cartridge.
// The fixture keeps ESP-NOW, display and autosave quiescent throughout.
static const char *TAG="R87-fixture";
static PcLink peer,*irl_plus;
static Emu *s_emu,*s_emu_buf;
static uint8_t *s_date;
static bool s_date_plus=true,s_emu_parked=true,s_present_on;
static bool s_emu_lent,s_bt_lent,s_snap_req,s_save_hold;
#include "plus_lcd_memory.inc"
int tc_ir_avail(void){return 0;}
int tc_ir_in(void){return -1;}
void tc_ir_out(uint8_t b){abort();}
void tc_irg_tx(int on,uint64_t c){pc_mark(&peer,on,c);}
int tc_irg_rx_low(uint64_t c){return pc_low(&peer,c);}
uint64_t tc_irg_rx_next(uint64_t c){return pc_next(&peer,c);}

#include "four.inc"
void app_main(void){
    ESP_ERROR_CHECK(uart_driver_install(UART_NUM_0,1024,0,0,NULL,0));
    const esp_partition_t *part=esp_partition_find_first(ESP_PARTITION_TYPE_DATA,
        ESP_PARTITION_SUBTYPE_ANY,"fixture");
    assert(part && part->size>=0xa00000);
    esp_partition_mmap_handle_t handle;
    const void *start=NULL;
    ESP_ERROR_CHECK(esp_partition_mmap(part,0,0xa00000,ESP_PARTITION_MMAP_DATA,&start,&handle));
    const uint8_t *rom=start,*src=rom+0x800000;
    const bool id=!memcmp(src,"R88I",4);
    if(!id && memcmp(src,"R86P",4)){puts("TN EMPTY");return;}
    uint32_t ctx=0;
    if(id)memcpy(&ctx,src+4,sizeof(ctx));
    src+=id?8:4;
    Emu *e=heap_caps_calloc(1,sizeof(Emu),MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
    uint16_t (*gram)[128]=heap_caps_malloc(32768,MALLOC_CAP_SPIRAM);
    uint8_t *ovl=heap_caps_malloc(OVL_SIZE*OVL_SLOTS,MALLOC_CAP_SPIRAM);
    assert(e && gram && ovl);
    if(id){
        if(ctx==0x2bc || ctx==0x2b8)tc_profile_id(&e->dev,ctx==0x2b8);
        else tc_profile_idl(&e->dev);
        if(ctx==0x553496){e->dev.nfc_pn512=true;e->dev.osc3_hz=30000000;}
        tc_cyc_word=1;tc_hle_mode=1;
    }else{
        tc_profile_plus_color(&e->dev);
        if(rom[0]==0x5e)e->dev.debug_strap_high=false;
        tc_cyc_word=2;
    }
    tc_init(e,rom,gram,ovl,OVL_SLOTS);
    tc_ir_setup(0,0);
#define TAKE(x) memcpy(&e->x,src,sizeof(e->x));src+=sizeof(e->x);
    PLUS_STATE(TAKE)
#undef TAKE
    memcpy(gram,src,32768);src+=32768;
    memcpy(ovl,src,OVL_SIZE*OVL_SLOTS);src+=OVL_SIZE*OVL_SLOTS;
    if(ctx==0x553496){four_test(e,src);return;}
    char mode=id?id_wait_mode(e,mem_read32(e,e->dev.ttbr_reset)):pc_mode(e,rom[0]==0x5e);
    if(id){
        assert(pc_carrier(mode));
        e->dev.ir_gpio=true;e->dev.ir_gpio_rx_bit=3;
    }
    assert(!memcmp(src,"END!",4) && e->ovl.n<=OVL_SLOTS && pc_armed(e));
    s_emu=s_emu_buf=e;
    s_date=e->dstram+0x16f;
    e->fw_ptr=e->a0ram;e->fw_len=0;
    colour_reserve();
    e=s_emu;
    assert(colour_external && esp_ptr_external_ram(e) && e==s_emu_buf);
    assert(e->fw_ptr==e->a0ram && s_date==e->dstram+0x16f);
    irl_plus=&peer;
    if(id)id_pages_begin(&pages,e);
    pc_reset(&peer,e,mode);
    printf("TN READY %c\n",peer.mode);
    for(;;){
        char in[PC_WIRE+2],out[PC_WIRE+1];
        int n=0;
        do{
            assert(n<PC_WIRE+1);
            assert(uart_read_bytes(UART_NUM_0,in+n,1,pdMS_TO_TICKS(120000))==1);
        }while(in[n++]!='\n');
        --n;
        if(n==1 && *in=='K')break;
        int r=pc_begin(&peer,in,n);
        for(;;){
            if(r==-1)printf("TN ERROR %d %u %u\n",peer.phase,peer.tx,(unsigned)pc_now(&peer));
            assert(r!=-1);
            if(r>0)printf("TN TX %.*s\n",r,out);
            if(!peer.running)break;
            r=pc_step(&peer,out);
        }
        puts("TN WAIT");
    }
    assert(peer.closed && (!id || id_pages_ok(e)));
    if(id){
        tc_ir_off();
        e->dev.ir_gpio=false;e->dev.ir_gpio_rx_bit=0;
        id_pages_end(true);
        assert(!id_armed(e));
    }
    assert(!pc_armed(e));
    irl_plus=NULL;
    colour_restore();
    e=s_emu;
    assert(!colour_external && e==s_emu_buf && esp_ptr_internal(e));
    assert(s_date==e->dstram+0x16f && e->lcd.gram==gram && e->ovl.mem[0]==ovl);
    uint64_t writes=e->lcd_writes;
    unsigned changes=0;
    for(int ms=0;ms<12000;ms++){
        assert(!tc_run(e,e->cycles+e->cmu.mclk_hz/1000+1));
        periph_rtc_ms(e);
        if(e->lcd_writes!=writes){writes=e->lcd_writes;changes++;}
    }
    assert(!e->stopped && !pc_armed(e) && changes>2);
    printf("TN DONE %u\n",changes);
}
