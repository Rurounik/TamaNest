// SPDX-License-Identifier: GPL-3.0-or-later
// Offline-only cartridge. CI uploads an image with an empty partition.
// The host supplies its own ROM and WAITING snapshot, never written back.
#include <assert.h>
#include "driver/uart.h"
#include "esp_partition.h"
#include "t18_wifi.h"
#include "t18_nest_link.h"
#include "mix_now.h"
#include "t18_game.c"

void t18rec_ble(int type,const uint8_t *p,int n){}
void tg18_link_out(const uint8_t *d,int n){}
bool t18ble_on(void){return false;}
void t18ble_service(bool a,bool b){}
void t18ble_stop_now(void){}
bool t18_peer_dma_ready(void){return true;}
/* Use the production arena management. A deterministic failure of only
 * the grow operation models a fragmented internal heap after teardown. */
#include "esp_memory_utils.h"
#include "esp_timer.h"
typedef struct { uint8_t data[65536]; } Emu;
static Emu *s_emu_buf;
static bool s_emu_lent,fragmented;
static void t18_peer_strip(bool loan){(void)loan;}
static void *test_resize(void *ptr,size_t n,uint32_t caps)
{
    if(fragmented && n==sizeof(Emu))return NULL;
    return heap_caps_realloc(ptr,n,caps);
}
#define heap_caps_realloc test_resize
#include "t18_cache.inc"
#undef heap_caps_realloc
void t18_xjit_release(void),t18_memo_release(void);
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
char fixture_mix_open(const uint8_t *,const uint8_t *,T18Wifi *);
void fixture_mix_end(char,bool);
void app_main(void){
    ESP_ERROR_CHECK(uart_driver_install(UART_NUM_0,1024,0,0,NULL,0));
    const esp_partition_t *part=esp_partition_find_first(ESP_PARTITION_TYPE_DATA,
        ESP_PARTITION_SUBTYPE_ANY,"fixture");
    assert(part && part->size>=0xa00000);
    esp_partition_mmap_handle_t handle;
    const void *start=NULL;
    ESP_ERROR_CHECK(esp_partition_mmap(part,0,0xa00000,ESP_PARTITION_MMAP_DATA,&start,&handle));
    const uint8_t *rom=start,*src=rom+0x800000;
    T18Wifi *w=heap_caps_calloc(1,sizeof(*w),MALLOC_CAP_SPIRAM);
    assert(w);
    const bool mix=!memcmp(src,"MX01",4);
    char activity;
    if(mix)activity=fixture_mix_open(rom,src,w);
    else{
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
        activity=t18g_ir_activity();
        assert(activity && t18g_ir_rx_enabled());
    }
    printf("TN READY %c\n",activity);
    unsigned host=hex_digit();line_end();
    bool interpreter=host&2;
    fragmented=host&4;
    if(!mix){
        s_emu_buf=heap_caps_calloc(1,sizeof(Emu),T18_FAST);
        assert(s_emu_buf);
        /* Keep only a board-sized budget for extra regions. The blank
         * runner has no display, radio or audio threads occupying SRAM. */
        unsigned fr=heap_caps_get_free_size(T18_FAST);
        if(fr>52*1024)s_xjx_reserve=fr-32*1024;
        if(!interpreter){
            assert(t18_cache_start());
            assert(t18_bt_lend_memory() && t18_pin && t18_xjit_on);
            t18_wifi_hold=true;
            t18_bt_unlend_memory();
            assert(s_bt_lent && t18_pin && t18_xjit_on);
        }else t18_xjit_on=0;
    }
    assert(t18_wifi_begin(w,(host&1)!=0));
    int64_t exchange_us=0;
    static const char hex[]="0123456789abcdef";
    for(;;){
        int64_t start_us=esp_timer_get_time();
        t18_wifi_step(w);
        exchange_us+=esp_timer_get_time()-start_us;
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
            if(mix){
                fixture_mix_end(activity,keep==1);
                puts("TN OK");
                return;
            }
            if(!keep)assert(activity==t18g_ir_activity());
            t18_wifi_hold=false;
            t18_bt_unlend_memory();
            if(!interpreter)assert(t18_xjit_on && !!t18_pin==fragmented);
            extern uint32_t t18_xj_runs,t18_xj_flushes;
            uint32_t runs=t18_xj_runs,flushes=t18_xj_flushes;
            int64_t t0=esp_timer_get_time();
            for(int i=0;i<3000;i++)t18g_run_us(1000,0);
            int64_t elapsed=esp_timer_get_time()-t0;
            printf("TN PERF %lld %lld %d %u %u %u\n",(long long)exchange_us,
                   (long long)elapsed,t18_xjit_on,(unsigned)s_xjx_bytes,
                   (unsigned)(t18_xj_runs-runs),(unsigned)(t18_xj_flushes-flushes));
            assert(interpreter || t18_xjit_on);
            if((host&8) && keep && activity=='P'){
                /* A complete PLAYDATE can outlive the wire by almost a
                 * minute. Exercise the diary entry and the return home. */
                for(int t=3000;t<57000;t+=2){
                    t18link_service();
                    t18g_run_us(2000,0);
                }
                uint32_t home_addr=t18g_home_byte();
                assert(home_addr && t18g_ram_rd(home_addr)==1 && !t18link_on());
                assert(interpreter || t18_xjit_on);
                puts("TN PERF HOME");
            }
            assert(t18g_snapshot());
            assert(!t18g_cow_fails());
            if(!interpreter){
                for(int i=0;i<3;i++){
                    assert(t18_bt_lend_memory());
                    t18g_run_us(2000,0);
                    t18_bt_unlend_memory();
                    assert(t18_xjit_on && !!t18_pin==fragmented && !s_bt_lent && !s_bt_shrunk);
                    t18g_run_us(2000,0);
                }
            }
            t18g_close();
            t18_xjit_on=0;
            t18_xjit_release();
            t18_cache_finish();
            t18_memo_release();
            assert(s_emu_buf && heap_caps_get_allocated_size(s_emu_buf)>=sizeof(Emu));
            assert(!t18_pin && !s_xjx_n && heap_caps_check_integrity_all(true));
            heap_caps_free(s_emu_buf);
            puts("TN OK");
            return;
        }
    }
}
