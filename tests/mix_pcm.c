#define main mix_local_driver
#include "mix_local.c"
#undef main
#include <math.h>
#include "our_classics/classic_audio.h"
#define AU_PIEZO CL_AUDIO_COUNT
static bool s_emu_running=true,s_cls,s_t18,s_pet_asleep,s_vintage_active;
static int s_sound=100,s_audio_mode=AU_PIEZO,guest_ms,s_audio_task_h;
static unsigned s_tone_hz;
static uint64_t guest_ns;
static int64_t esp_timer_get_time(void) { return guest_ms*1000LL; }
static uint64_t read_cycles(void) { return guest_ns; }
#define xTaskNotifyGive(...) abort()
#define ulTaskNotifyTake(...) abort()
#define s_spk_dev 1
#define pdMS_TO_TICKS(t) (t)
static void vTaskDelay(unsigned ms);
static void audio_power(bool on);
static void esp_codec_dev_write(int device,const int16_t *pcm,size_t bytes);
#include "pcm.inc"
static unsigned played,clips,peak,nonzero,rests,blips;
enum { CONFIRM=108520, STALL=CONFIRM+90, PAUSE=800 };
static int hearts,air_ms,first=-1,last_pcm=-1;
static unsigned audible,during_pause,edges;
static uint64_t attack,sounding;
static uint32_t checksum=2166136261u;
static void audio_power(bool on) { s_audio_open=on; }
static void esp_codec_dev_write(int device,const int16_t *pcm,size_t bytes)
{
    assert(device && bytes==2*AUDIO_CHUNK);
    for (unsigned i=0;i<AUDIO_CHUNK;i++) {
        unsigned a=abs((int)pcm[i]);
        if (a>peak) peak=a;
        if (a>=32767) clips++;
        if (a) nonzero++;
        if (hearts && air_ms>=CONFIRM && air_ms<CONFIRM+220)
            checksum=(checksum^(uint16_t)pcm[i])*16777619u;
        if (hearts && a && air_ms>=CONFIRM) {
            if (first<0) first=air_ms;
            last_pcm=air_ms;
            audible++;
            if (hearts==2 && air_ms>=STALL+100 && air_ms<STALL+PAUSE) during_pause++;
        }
        played++;
    }
    vTaskDelay(1000*AUDIO_CHUNK/AUDIO_RATE);
}
static int button(int t)
{
    if (t<9500) return 0;
    if (t<26000) return (t-9500)%500<120 ? (t<10000?1:2) : 0;
    if (hearts) {
        /* Enter the native connection menu, choose Playdate, then press
         * B at the hearts screen. Time zero for the cue is ROM delivery. */
        static const int keys[]={102000,102500,103000,103500,104000,105700,106800,CONFIRM};
        for (int i=0;i<8;i++) if (t>=keys[i] && t<keys[i]+120) return i<4?1:2;
        return 0;
    }
    static const int at[]={102000,102620,103190,104010,104830,112050};
    for (int i=0;i<6;i++) if (t>=at[i] && t<at[i]+120) return i<2?1:i==5?4:2;
    return 0;
}
static void vTaskDelay(unsigned ms)
{
    static StableNote note;
    static uint64_t last;
    while (ms--) {
        /* An artificial producer freeze keeps the physical speaker
         * moving. No missing guest cycles are made up after the pause. */
        int t=air_ms++;
        if (hearts==2 && t>=STALL && t<STALL+PAUSE) continue;
        s_mix_link_audio=hearts && tc_mix_ir_enabled(&guest);
        if (hearts && guest_ms==CONFIRM) assert(s_mix_link_audio);
        periph_buttons(&guest,button(guest_ms));
        uint64_t until=(uint64_t)(++guest_ms)*30000;
        while (guest.cycles<until) {
            uint64_t end=guest.cycles+20000;
            assert(!tc_run(&guest,end<until?end:until));
            guest_ns=guest.cycles*1000000000ULL/30000000;
            uint32_t hz=periph_tone_hz(&guest);
            const uint8_t *r=guest.ioram+0x1180;
            if ((r[0]&1) && (r[6]+r[7]*256)==2000 && (r[8]+r[9]*256)==1000) {
                assert(hz==0);
                rests++;
            }
            uint32_t before=s_tone_last;
            stable_sample(&note,guest_ns,hz);
            if (before!=s_tone_last) {
                uint64_t change=s_tone_q[(s_tone_head-1)&(TONE_Q-1)].ns;
                if (before && change-last<1000000ULL) blips++;
                if (hearts && guest_ms>=CONFIRM && guest_ms<CONFIRM+180) {
                    assert(edges<8 && (!!hz)==!(edges&1));
                    if (hz) attack=change;
                    else {
                        assert(change-attack>=21000000ULL && change-attack<=25000000ULL);
                        sounding+=change-attack;
                    }
                    edges++;
                }
                last=change;
            }
        }
        periph_rtc_ms(&guest);
    }
}
int main(int argc,char **argv)
{
    assert(argc==2 || argc==3);
    if (argc==3) hearts=atoi(argv[2]);
    FILE *f=fopen(argv[1],"rb");
    assert(f && fread(rom,1,sizeof rom,f)==sizeof rom);
    fclose(f);
    tc_profile_mix(&guest.dev);
    begin();
    s_mix_audio=true;
    audio_task(NULL);
    printf("PCM %u samples, peak %u, clipped %u, rests %u slices, short tones %u, waits %u, starved %u, full %u\n",
           played,peak,clips,rests,blips,s_t18_note_waits,mix_audio_starved,mix_audio_full);
    if (hearts) {
        fprintf(stderr,"hearts %d, %u edges, native %.2f ms, PCM %.2f ms, span %d ms, leak %u\n",
            hearts,edges,sounding/1e6,audible*1000.0/AUDIO_RATE,last_pcm-first,during_pause);
        printf("cue %08x\n",checksum);
        assert(first>=CONFIRM && first<CONFIRM+100 && edges==8 && !during_pause);
        assert(audible>75*AUDIO_RATE/1000 && audible<120*AUDIO_RATE/1000);
        assert(last_pcm-first<=136);
    }
    assert(nonzero>10000 && !blips && !clips && rests && !mix_audio_full);
    if (hearts!=2) assert(!mix_audio_starved);
    assert(!guest.stopped && !guest.flash_lost_writes);
    return 0;
}
