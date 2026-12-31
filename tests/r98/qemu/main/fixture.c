// SPDX-License-Identifier: GPL-3.0-or-later
// Offline-only cartridge. CI uploads an image with an empty partition.
// The host supplies its own ROM and WAITING snapshot, never written back.
#include <assert.h>
#include "driver/uart.h"
#include "esp_partition.h"
#include "t18_wifi.h"
#include "mix_now.h"
#include "t18_game.c"

void t18rec_ble(int type,const uint8_t *p,int n){}
void tg18_link_out(const uint8_t *d,int n){}
bool t18ble_on(void){return false;}
void t18ble_service(bool a,bool b){}
void t18ble_stop_now(void){}
bool t18_peer_dma_ready(void){return true;}
bool t18_bt_shrink_memory(size_t n){return false;}
void t18_bt_unshrink_memory(void){}
bool t18_bt_lend_memory(void){return false;}
void t18_bt_unlend_memory(void){}
void mix_now_shutdown(void){}
NestNowView nest_now_poll(bool open,bool ready,bool preempt,int64_t now){return (NestNowView){0};}
static unsigned hex_digit(void)
{
    uint8_t c;
    assert(uart_read_bytes(UART_NUM_0,&c,1,pdMS_TO_TICKS(120000))==1);
    if(c>='0' && c<='9')return c-'0';
    assert(c>='a' && c<='f');
    return c-'a'+10;
}
static void line_end(void)
{
    uint8_t c;
    assert(uart_read_bytes(UART_NUM_0,&c,1,pdMS_TO_TICKS(120000))==1 && c=='\n');
}
void app_main(void){
    ESP_ERROR_CHECK(uart_driver_install(UART_NUM_0,1024,0,0,NULL,0));
    const esp_partition_t *part=esp_partition_find_first(ESP_PARTITION_TYPE_DATA,
        ESP_PARTITION_SUBTYPE_ANY,"fixture");
    assert(part && part->size>=0xa00000);
    esp_partition_mmap_handle_t handle;
    const void *start=NULL;
    ESP_ERROR_CHECK(esp_partition_mmap(part,0,0xa00000,ESP_PARTITION_MMAP_DATA,&start,&handle));
    const uint8_t *rom=start,*src=rom+0x800000;
    SavHdr h;
    memcpy(&h,src,sizeof h);
    if(h.magic!=SAV_MAGIC){puts("TN EMPTY");return;}
    const uint8_t *banks[128];
    for(unsigned i=0;i<128;i++)banks[i]=rom+i*65536;
    assert(t18g_open(banks,NULL));
    assert(h.rom_fp==s_rom_fp && h.ver==SAV_VER && h.state_len==tg18_state_size(T) &&
           h.sram_len==T18_SRAM_SIZE && h.nsec<460);
    src+=sizeof h;
    assert(tg18_load_state(T,src,h.state_len)==0);
    src+=h.state_len;
    r64_new_boot();
    memcpy(t18_sram,src,T18_SRAM_SIZE);
    src+=T18_SRAM_SIZE;
    for(unsigned i=0;i<h.nsec;i++){
        uint32_t sector;
        memcpy(&sector,src,4);src+=4;
        assert(sector<2048);
        uint8_t *out=cow(sector/16);
        assert(out);
        memcpy(out+(sector%16)*SEC,src,SEC);src+=SEC;
    }
    t18g_set_native_rate(40);
    char activity=t18g_ir_activity();
    assert(activity && t18g_ir_rx_enabled());
    T18Wifi *w=heap_caps_calloc(1,sizeof(*w),MALLOC_CAP_SPIRAM);
    assert(w);
    printf("TN READY %c\n",activity);
    unsigned host=hex_digit();line_end();
    assert(t18_wifi_begin(w,host!=0));
    static const char hex[]="0123456789abcdef";
    for(;;){
        t18_wifi_step(w);
        if(w->result==ON_MORE)continue;
        if(w->result==ON_WRITE){
            printf("TN WRITE %u\n",w->nout);
            for(unsigned i=0;i<w->nout;i+=192){
                char line[385];
                unsigned j=0;
                while(i+j<w->nout && j<192){
                    uint8_t v=w->out[i+j];
                    line[j*2]=hex[v>>4];line[j*2+1]=hex[v&15];j++;
                }
                line[j*2]=0;printf("TN %s\n",line);
            }
        }else if(w->result==ON_READ){
            puts("TN READ");
            unsigned n=0;
            for(int j=0;j<4;j++)n=n*16+hex_digit();
            line_end();
            assert(n && n<=ON_CAP);
            for(unsigned i=0;i<n;){
                puts("TN NEXT");
                // One block plus newline fits in the 128-byte UART FIFO.
                for(unsigned j=0;j<48 && i<n;j++){
                    unsigned hi=hex_digit();
                    w->in[i++]=(hi<<4)|hex_digit();
                }
                line_end();
            }
            w->nin=n;
        }else{
            if(w->result!=ON_DONE)printf("TN FAILED at %u ms %u frames\n",w->ms,w->frames);
            assert(w->result==ON_DONE);
            printf("TN DONE %u\n",w->frames);
            unsigned keep=hex_digit();line_end();
            t18_wifi_end(w,keep==1);
            if(!keep)assert(activity==t18g_ir_activity());
            for(int i=0;i<750;i++)t18g_run_us(1000,0);
            assert(!t18g_cow_fails());
            puts("TN OK");
            return;
        }
    }
}
