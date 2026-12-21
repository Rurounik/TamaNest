/* Deterministic latency and guest-clock hold test. Timestamps use the host
 * write callback, before the driver or amplifier. No ROM is needed. */
#include <stdbool.h>
#include <stdint.h>
#include <assert.h>
#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "esp_heap_caps.h"
#include "our_classics/classic_audio.h"
#define EXT_RAM_BSS_ATTR
#define AU_PIEZO CL_AUDIO_COUNT
#define xTaskNotifyGive(...) abort()
#define ulTaskNotifyTake(...) abort()
#define s_spk_dev 1
#define pdMS_TO_TICKS(t) (t)
static bool s_emu_running=true,s_t18=true,s_pet_asleep,s_cls,s_vintage_active;
static int s_audio_task_h,s_sound=100,s_audio_mode,guest_ms;
static uint32_t s_tone_hz;
static void *s_emu;
static uint64_t ns;
static uint64_t read_cycles(void) {return ns;}
static int64_t esp_timer_get_time(void) {return guest_ms*1000LL;}
static void vTaskDelay(unsigned ms);
static void audio_power(bool on);
static void esp_codec_dev_write(int device,const int16_t *pcm,size_t bytes);
#include "pcm.inc"
static unsigned short_at,long_at,tail,during,resumed;
static void audio_power(bool on) {s_audio_open=on;}
static void vTaskDelay(unsigned ms)
{
    while(ms--) {
        guest_ms++;
        if (guest_ms>1950 && guest_ms<=2300) continue;
        ns+=1000000;
        unsigned t=ns/1000000;
        unsigned hz=t>=500 && t<532 ? 1000 :
            t>=1000 && t<1180 ? 1500 : t>=1700 && t<2200 ? 1047 : 0;
#ifdef BASELINE
        tone_push(ns,hz);
#else
        static StableNote note;
        stable_sample(&note,ns,hz);
#endif
    }
}
static void esp_codec_dev_write(int device,const int16_t *pcm,size_t bytes)
{
    assert(device && bytes==AUDIO_CHUNK*sizeof(*pcm));
    for(unsigned i=0;i<AUDIO_CHUNK;i++) if (pcm[i]) {
        const unsigned at=guest_ms+i/(AUDIO_RATE/1000);
        if (!short_at) short_at=at;
        if (at<900) tail=at;
        if (!long_at && at>=900) long_at=at;
        if (at>=2150 && at<2300) during++;
        if (at>=2350 && at<2500) resumed++;
    }
    vTaskDelay(1000*AUDIO_CHUNK/AUDIO_RATE);
}
int main(int argc,char **argv)
{
    assert(argc==2);
    setbuf(stdout,NULL);
    s_audio_mode=atoi(argv[1]);
    s_audio_open=true;
#ifndef BASELINE
    StableNote probe={0};
    stable_sample(&probe,1000000,1234);
    stable_sample(&probe,1750000,0);
    assert(!s_tone_head);
#endif
    audio_task(NULL);
    printf("profile %d, first samples after %u/%u ms, short sound %u ms, nonzero while stopped %u, resumed %u\n",
        s_audio_mode,short_at-500,long_at-1000,tail+1-short_at,during,resumed);
#ifndef BASELINE
    assert(short_at>=532 && short_at<=540 && long_at>=1096 && long_at<=1104);
    assert(!during && resumed>0 && !t18_audio_full);
#endif
}
