// SPDX-License-Identifier: GPL-3.0-or-later
// Two independent S3s. This image is always built with an empty fixture slot.
#include "plus_wire.h"
#include "state.h"
#include "driver/uart.h"
#include "esp_partition.h"
#include "esp_heap_caps.h"
#include <assert.h>
#include <stdio.h>

static PcLink peer;
int tc_ir_avail(void){return 0;}
int tc_ir_in(void){return -1;}
void tc_ir_out(uint8_t b){abort();}
void tc_irg_tx(int on,uint64_t c){pc_mark(&peer,on,c);}
int tc_irg_rx_low(uint64_t c){return pc_low(&peer,c);}
uint64_t tc_irg_rx_next(uint64_t c){return pc_next(&peer,c);}

void app_main(void){
    ESP_ERROR_CHECK(uart_driver_install(UART_NUM_0,1024,0,0,NULL,0));
    const esp_partition_t *part=esp_partition_find_first(ESP_PARTITION_TYPE_DATA,
        ESP_PARTITION_SUBTYPE_ANY,"fixture");
    assert(part && part->size>=0x440000);
    esp_partition_mmap_handle_t handle;
    const void *start=NULL;
    ESP_ERROR_CHECK(esp_partition_mmap(part,0,0x440000,ESP_PARTITION_MMAP_DATA,&start,&handle));
    const uint8_t *rom=start,*src=rom+0x400000;
    if(memcmp(src,"R86P",4)){puts("TN EMPTY");return;}
    src+=4;
    Emu *e=heap_caps_calloc(1,sizeof(Emu),MALLOC_CAP_SPIRAM);
    uint16_t (*gram)[128]=heap_caps_malloc(32768,MALLOC_CAP_SPIRAM);
    uint8_t *ovl=heap_caps_malloc(OVL_SIZE*OVL_SLOTS,MALLOC_CAP_SPIRAM);
    assert(e && gram && ovl);
    tc_profile_plus_color(&e->dev);
    if(rom[0]==0x5e)e->dev.debug_strap_high=false;
    tc_cyc_word=2;
    tc_init(e,rom,gram,ovl,OVL_SLOTS);
    tc_ir_setup(0,0);
#define TAKE(x) memcpy(&e->x,src,sizeof(e->x));src+=sizeof(e->x);
    PLUS_STATE(TAKE)
#undef TAKE
    memcpy(gram,src,32768);src+=32768;
    memcpy(ovl,src,OVL_SIZE*OVL_SLOTS);src+=OVL_SIZE*OVL_SLOTS;
    assert(!memcmp(src,"END!",4) && e->ovl.n<=OVL_SLOTS && pc_armed(e));
    pc_reset(&peer,e,pc_mode(e,rom[0]==0x5e));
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
    assert(peer.closed && !pc_armed(e));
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
