// SPDX-License-Identifier: GPL-3.0-or-later
// cc -std=gnu17 -O2 -Imain -Icomponents/dmc tests/digivice_audio.c -o /tmp/dva && /tmp/dva
// A monotonic counter, one scheduled producer stall, and a paced 32 kHz sink.
#include <assert.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <stdio.h>
#define EXT_RAM_BSS_ATTR
#define AUDIO_CHUNK 256
#define AUDIO_WAKE_MS 150
#define pdTRUE 1
#define pdMS_TO_TICKS(t) (t)
#define portMAX_DELAY 0x7fffffff
enum { CL_AUDIO_ORIGINAL,CL_AUDIO_FILTERED,CL_AUDIO_ENHANCED,AU_PIEZO };
static int s_sound=100,s_audio_mode;
static bool s_spk_dev=true,s_audio_open=true,s_vlcd_direct;
static void audio_power(bool on){s_audio_open=on;}
static void vTaskDelay(int n){(void)n;}
static void ulTaskNotifyTake(int a,int b){(void)a;(void)b;}
static void esp_codec_dev_write(bool dev,const int16_t *pcm,int n) {
    assert(dev && pcm && n==AUDIO_CHUNK*2);
}
#include "tamagezi_audio.inc"

#include "digivice_pcm.h"

// Stand-in for the cartridge mixer. End a cue partway through a batch
// without padding the result. A real cartridge is exercised by dvr54.
struct Digivice {unsigned left;int16_t sample;};
bool dv_sound_active(const Digivice *d) {return d->left!=0;}
bool dv_audio(Digivice *d,unsigned n,void (*emit)(int16_t)) {
    while(n-- && d->left) {
        --d->left;
        if(emit)emit(d->sample);
    }
    return d->left!=0;
}
static void boundaries(void) {
    int16_t block[AUDIO_CHUNK];
    DvPcm state={0};
    Digivice cue={16,12000};
    tgz_head=tgz_tail=tgz_writer.w=UINT32_MAX-19u;
    ++tgz_generation;
    tgz_music_buffer=1;
    tgz_drops=tgz_underruns=0;
    dv_pcm_write(&state,&cue,32,true);
    dv_pcm_write(&state,&cue,32,true);
    assert(state.quiet==48);
    cue=(Digivice){24,-16000};
    dv_pcm_write(&state,&cue,24,true);
    assert(state.joins==1 && state.restored==48);
    tgz_play(block);
    for(int i=0;i<AUDIO_CHUNK;++i)
        assert(block[i]==(i<16?12000:i>=64 && i<88?-16000:0));
    assert(tgz_head==tgz_tail);
    // If the previous tail drained before the next burst, the gap has
    // already played. A short effect must pass on the first codec write.
    cue=(Digivice){17,2345};
    dv_pcm_write(&state,&cue,120,true);
    tgz_play(block);
    assert(block[0]==2345 && block[16]==2345 && !block[17]);
    cue=(Digivice){1,4567};
    dv_pcm_write(&state,&cue,1,true);
    tgz_play(block);
    assert(block[0]==4567 && !block[1] && state.joins==1);
    // No writes on mute. Check the codec wake plus a late 80 ms slice.
    cue=(Digivice){33,5678};
    dv_pcm_write(&state,&cue,90,false);
    assert(!state.quiet && tgz_head==tgz_tail);
    cue=(Digivice){32*(AUDIO_WAKE_MS+80),8910};
    s_audio_open=false;
    tgz_play(block);
    assert(s_audio_open);
    dv_pcm_write(&state,&cue,32*AUDIO_WAKE_MS,true);
    dv_pcm_write(&state,&cue,32*80,true);
    unsigned total=0;
    while(tgz_head!=tgz_tail) {
        unsigned old=tgz_tail;
        tgz_play(block);
        assert(tgz_tail!=old);
        for(unsigned i=0;i<tgz_tail-old;i++)assert(block[i]==8910);
        total+=tgz_tail-old;
    }
    assert(total==32*(AUDIO_WAKE_MS+80));
    // A late writer may use only the spare room for silence.
    tgz_writer.w=tgz_head=tgz_tail+TGZ_PCM_SIZE-40;
    state.quiet=64;
    cue=(Digivice){32,999};
    dv_pcm_write(&state,&cue,32,true);
    assert(tgz_head-tgz_tail==TGZ_PCM_SIZE && state.restored==56);
    for(unsigned i=1;i<=32;++i)assert(tgz_pcm[(tgz_head-i)&(TGZ_PCM_SIZE-1)]==999);
    assert(!tgz_underruns && !tgz_drops);
    tgz_tail=tgz_head;
    puts("Cue gaps, short effects, counter wrap, mute, cold start and full ring passed");
}

static unsigned simulate(bool music,unsigned stall) {
    int16_t block[AUDIO_CHUNK];
    unsigned produced=0,read=0;
    tgz_head=tgz_tail=tgz_writer.w=tgz_drops=tgz_underruns=0;
    tgz_music_buffer=music;
    ++tgz_generation;
    for(unsigned tick=0;tick<300;tick++) {
        // Hold a series of 8 ms batches, then catch up in order.
        if(tick<100 || tick>=100+stall) {
            tgz_audio_begin();
            while(produced<(tick+1)*AUDIO_CHUNK)tgz_sample((int16_t)++produced);
            tgz_audio_end(tick!=299);
        }
        unsigned start=tgz_tail;
        tgz_play(block);
        if(music && tgz_tail!=start)for(unsigned j=0;j<tgz_tail-start;j++)
            assert(block[j]==(int16_t)++read);
    }
    while(tgz_head!=tgz_tail) {
        unsigned start=tgz_tail;
        tgz_play(block);
        assert(tgz_tail!=start);
        if(music)for(unsigned j=0;j<tgz_tail-start;j++)assert(block[j]==(int16_t)++read);
    }
    assert(!tgz_drops && (!music || read==produced));
    return tgz_underruns;
}
int main(void) {
    tgz_active=1;
    unsigned base=simulate(false,10),music=simulate(true,10);
    printf("80 ms test stall: %u standard and %u D-Ark music underruns\n",base,music);
    assert(base>0 && music==0);
    for(unsigned n=1;n<=13;n++)assert(!simulate(true,n));
    boundaries();
    int16_t block[AUDIO_CHUNK];
    tgz_music_buffer=0;
    tgz_audio_begin();tgz_sample(12345);tgz_audio_end(false);
    tgz_play(block);
    assert(block[0]==12345 && block[1]==0);
}
