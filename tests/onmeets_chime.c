/* Replay the actual game in the emulator task, slow only the producer.
 * The 32 kHz sink measures samples delivered by the actual mixer. */
#define WG_AUDIO_DRIVER
#define main seed_main
#include "onmeets_local.c"
#undef main
static int factor;
static int16_t sound[AUDIO_RATE*9];
static unsigned used, validated, ready_samples[3], ready_count;
/* Check the decoder with a real cue, a silent timer, a wrong pitch
 * and an unrecognized command. Changes are local to this test process. */
static void check_trigger(void)
{
    const WgNotes *meta=&s_wg_notes[(s_tone_head-1)&(TONE_Q-1)];
    uint16_t pitches[4]={0};
    const uint32_t first=meta->pitch[0];
    assert(first && t18g_wg_score(first,pitches));
    assert(!memcmp(pitches,meta->pitch,sizeof pitches));
    assert(!t18g_wg_score(0,pitches) && !t18g_wg_score(first+1,pitches));
    t18_sram[0xbd60]^=1;
    assert(!t18g_wg_score(first,pitches));
    t18_sram[0xbd60]^=1;
    validated++;
}
static void vTaskDelay(unsigned ms)
{
    for(unsigned i=0;i<ms;i+=2){
        unsigned now=gns/1000000;
        unsigned pos=(now-8000)%1800;
        if (pos>=104 && pos<248 && ((guest_ms/2)%factor)) {
            guest_ms+=2;
            continue;
        }
        step(now<13400 && pos<86 ? 2:0,2000);
        if (t18g_wg_presented()) {
            assert(ready_count<3);
            ready_samples[ready_count++]=used;
        }
        if (wg_cues!=validated) check_trigger();
    }
}
static void esp_codec_dev_write(int dev,const int16_t *pcm,size_t len)
{
    assert(dev && len==AUDIO_CHUNK*2 && used+AUDIO_CHUNK<=sizeof sound/2);
    memcpy(sound+used,pcm,len);
    used+=AUDIO_CHUNK;
    vTaskDelay(AUDIO_CHUNK*1000/AUDIO_RATE);
}
static void run_idle(int ms) {
    for(int i=0;i<ms;i+=2){ step(0,2000); s_tone_tail=s_tone_head; }
}
int main(int argc,char **argv)
{
    static uint8_t rom[8388608];const uint8_t *blk[128];
    assert(argc==5);
    setbuf(stdout,NULL);
    factor=atoi(argv[3]);s_audio_mode=atoi(argv[4]);
    FILE *f=fopen(argv[1],"rb");assert(f && fread(rom,1,sizeof rom,f)==sizeof rom);fclose(f);
    for(int i=0;i<128;i++) blk[i]=rom+65536*i;
    if (factor==1 && s_audio_mode==0) {
        /* A nearly matching cartridge with one changed code bank must
         * not accidentally enter the Wonder path, even on a hot reopen. */
        for (unsigned i=0x12;i<=0x15;i++) {
            unsigned off=i*65536u+65535;
            rom[off]^=1;
            assert(t18g_open(blk,NULL) && !t18g_wonder());
            t18g_close();
            rom[off]^=1;
        }
    }
    assert(t18g_open(blk,NULL) && t18g_load(argv[2]));
    assert(t18g_wonder());
    t18g_set_cpu_k(4);t18g_set_native_rate(40);t18g_set_draw_mode(2);
    t18_hle_q=t18_fp_q=16; s_fast_menus=s_audio_open=true;
    run_idle(500);
    t18g_set_time(2026,12,20,12,0,0);
    run_idle(7500);
    wg_cues=0;
    audio_task(NULL);
    printf("factor %d mode %d recognized %u interrupted %u PCM",factor,s_audio_mode,wg_cues,wg_interrupted);
    unsigned start=0,last=0,n=0,previous=0;
    for (unsigned k=0;k<used;k++) {
        if (sound[k]) {
            if (!start) start=k;
            last=k;
        } else if(start && k-last>=64) {
            unsigned duration=last-start+1;
            printf(" %.2f/%.2f",start/32.,duration/32.);
#ifndef REPORT
            assert(duration>=31*32 && duration<=34*32);
            if(n%4) assert(abs((int)(start-previous)-1280)<=3);
            else {
                assert(n/4<ready_count);
                assert(start>=ready_samples[n/4] && start-ready_samples[n/4]<AUDIO_CHUNK+4);
            }
#endif
            n++; previous=start;start=0;
        }
    }
    puts("");
#ifndef REPORT
    assert(wg_cues==3 && ready_count==3 && validated==3 && !wg_interrupted && n==12 && !t18_audio_full);
#endif
    t18g_close();
    assert(!t18g_wonder());
}
