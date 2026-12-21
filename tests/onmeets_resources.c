/* Deterministic display-task acknowledgements and in-memory NVS. */
#include <assert.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "our_classics/classic_audio.h"
#define AU_PIEZO CL_AUDIO_COUNT
#define ESP_LOGI(...)
#define MALLOC_CAP_INTERNAL 1
#define MALLOC_CAP_8BIT 2
static bool s_present_on=true,s_vlcd_direct,s_emu_running=true;
static bool peer_strip_request,peer_strip_released,blocked;
static unsigned s_present_req=1;
static void *s_strip2;
static void *game_second_strip(void) {return malloc(16384);}
static int64_t now;
static int64_t esp_timer_get_time(void) {return now;}
static void xSemaphoreGive(unsigned s) {assert(s==1);}
static void vTaskDelay(int ms)
{
    now+=1000*ms;
    if(blocked)return;
#include "display.inc"
}
static int fake_buffer;
typedef int Emu;
static Emu *s_emu_buf=&fake_buffer;
static int s_xjx_n=1,free_kb;
static bool s_bt_lent,s_bt_shrunk,s_emu_lent;
int t18_xjit_on=1;
int t18_xjit_cache_ready(void) {return 1;}
void t18_xjit_set_cache(void *p,uint32_t bytes) {assert(p && bytes==sizeof(Emu));}
void t18_xjit_free(void) {}
static void t18_extra_cache_free(void) {s_xjx_n=0;}
static void t18_extra_cache(void) {s_xjx_n=1;}
static size_t heap_caps_get_free_size(unsigned caps)
{
    assert(caps==3);
    return (free_kb+(s_strip2?0:16))*1024u;
}
#define ESP_OK 0
#define NVS_READWRITE 1
#define NVS_READONLY 0
typedef int nvs_handle_t;
static int32_t saved=-1,choice;
static bool s_t18=true,mix_pet,s_cls;
static Emu *s_emu;
static char s_audio_file[64];
static uint8_t s_audio_mode;
static void clock_sync_load(const char *name) {}
static void audio_key(char *out,size_t len,const char *name) {snprintf(out,len,"au");}
static int nvs_open(const char *name,int mode,nvs_handle_t *h) {*h=1;return 0;}
static void nvs_get_i32(int h,const char *key,int32_t *v) {if(saved>=0)*v=saved;}
static void nvs_set_i32(int h,const char *key,int32_t v) {saved=v;}
static void nvs_erase_key(int h,const char *key) {saved=-1;}
static void nvs_close(int h) {}
static void nvs_commit(int h) {}
#define option_pick(...) choice
#define audio_name(n) "name"
#include "resources.inc"
int main(void)
{
    s_strip2=game_second_strip();
    int64_t t0=now;
    assert(!t18_peer_dma_ready() && peer_strip_request && now==t0 && s_strip2);
    assert(!t18_peer_dma_ready() && now==t0);
    vTaskDelay(1);
    assert(t18_peer_dma_ready() && peer_strip_released && !s_strip2);
    t18_peer_strip(false);
    assert(s_strip2 && !peer_strip_request && !peer_strip_released);
    free_kb=44;
    assert(!t18_bt_shrink_memory(56*1024) && !s_strip2 && s_xjx_n && t18_xjit_on);
    t18_peer_strip(false);
    assert(s_strip2 && !peer_strip_released);
    free_kb=25;
    assert(t18_bt_shrink_memory(56*1024) && !s_strip2 && !s_xjx_n);
    t18_bt_unshrink_memory();
    assert(s_strip2 && s_xjx_n && t18_xjit_on);
    blocked=true;
    int64_t start=now;
    assert(t18_bt_shrink_memory(56*1024) && s_strip2 && now-start==35000);
    blocked=false;
    t18_bt_unshrink_memory();
    assert(s_strip2 && s_xjx_n && !peer_strip_request && !peer_strip_released);
    assert(t18_bt_shrink_memory(0) && s_strip2 && !peer_strip_request);
    t18_bt_unshrink_memory();
    free(s_strip2);
    for(int i=0;i<2;i++) {
        s_t18=!i; mix_pet=i; s_emu=i ? &fake_buffer:NULL; saved=-1;
        audio_mode_load("test");
        assert(s_audio_mode==(i?AU_PIEZO:CL_AUDIO_ORIGINAL));
        for (choice=CL_AUDIO_ENHANCED;choice>=0;choice--) {
            audio_pick(); s_audio_mode=255;
            audio_mode_load("test");assert(s_audio_mode==choice);
        }
    }
    s_t18=false;mix_pet=false;saved=-1;
    audio_mode_load("test"); assert(s_audio_mode==CL_AUDIO_ENHANCED);
    puts("DMA loan, 35 ms timeout, cache fallback, phone path and audio settings OK");
}
