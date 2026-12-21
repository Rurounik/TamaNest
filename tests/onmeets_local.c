/* Linux replay. No SDK or game data included. The ARM core, T18 wrapper,
 * menu decisions, frame publication, EZTOOLS and audio are production C. */
#include <assert.h>
#include <math.h>
#include "t18soc.c"
#include "t18_game.c"
#include "wg_panel.h"
static WgDisplay wg_disp;
#include "our_classics/classic_audio.h"
#include "limits.inc"
#ifndef PAIR_TEST
void tg18_link_out(const uint8_t*d,int n) {}
#endif
void t18rec_ble(int x,const uint8_t*d,int n) {}
#ifdef PAIR_TEST
#include "t18_ble.h"
#include "t18_nest_link.h"
#else
void tg18_link_ir_arm(void) {}
void tg18_link_ir_out(uint8_t b) {}
int tg18_link_ir_fast(void) {return 1;}
int tg18_link_ir_avail(void) {return 0;}
int tg18_link_ir_in(uint8_t*b) {return 0;}
unsigned tg18_link_ir_tx_room(void) {return 16;}
unsigned tg18_link_ir_in_many(uint8_t*d,unsigned n) {return 0;}
#endif
#define EXT_RAM_BSS_ATTR
#define AU_PIEZO CL_AUDIO_COUNT
#define xTaskNotifyGive(...) abort()
#define ulTaskNotifyTake(...) abort()
#define pdMS_TO_TICKS(t) (t)
#define s_spk_dev 1
static bool s_emu_running=true,s_t18=true,s_cls,s_pet_asleep,s_vintage_active;
static bool s_present_on=true,s_vlcd_direct,radio;
static int s_sound=100,s_audio_mode=CL_AUDIO_ORIGINAL,guest_ms,s_audio_task_h,s_time_warp=1;
static uint32_t s_tone_hz;
static uint64_t gns;
static uint64_t read_cycles(void) {return gns;}
static int64_t esp_timer_get_time(void) {return guest_ms*1000LL;}
static void vTaskDelay(unsigned ms);
static void audio_power(bool on);
static void esp_codec_dev_write(int device,const int16_t *pcm,size_t bytes);
static struct {uint8_t *a0ram;} *s_emu;
static struct {int param,seconds,sleep;} *mix_pet;
typedef struct {unsigned pts;} CareInfo;
#ifndef PAIR_TEST
#define t18link_on() radio
#endif
#define mix_at_home(...) false
#define mix_now_busy() false
#define mix_read_param(...) (abort(),0)
#define mix_write_param(...) abort()
#define care_find(...) NULL
#define care_p(...) NULL
#include "tools.inc"
#include "pcm.inc"

#define GRAM_W T18G_W
#define GRAM_H T18G_H
#define xSemaphoreTake(...) ((void)0)
#define xSemaphoreGive(...) ((void)0)
static bool s_ready_new,s_lcd_off_shown,s_show_all,s_t18_scr_on;
static uint32_t s_t18_pic_n,s_t18_wake_pic0;
static int64_t s_ready_t;
static uint16_t s_ready[128*128];
static bool s_fast_menus, s_t18rec;
static unsigned saved,frames,draws,repeats,hash=1,tones,shorts,dc_checked;
static unsigned played,nonzero,peak,clips,boosts,sv_boosts;
static unsigned long long last_change;
extern uint32_t t18_hle_q,t18_fp_q,t18_fp_calls;
static void step(int gmask,int us)
{
    static StableNote t18_note;
    static uint64_t wg_sound_ns;
    s_wg_hybrid=t18g_wonder(); wg_score_read=t18g_wg_score;
    static int previous_mask,cpu_k=4,cpu_ok,home_shorts;
    static uint64_t boost_end,home_end,s_t18rec_gns;
    static int64_t boost_t0,boost_us,sv_last;
    static bool sv_on;
    static uint32_t idle_avg,sv_prev;
#ifdef PAIR_TEST
    const bool peer_flash=t18link_peer_active();
    if (peer_flash) { sv_on=false; t18_fp_q=t18_hle_q=16; }
#else
    const bool peer_flash=false;
#endif
    const int64_t s0_=esp_timer_get_time();
    const uint64_t idle0=t18g_idle_ticks();
    const uint32_t before=s_tone_last;
    int64_t dg_last,owed=us*1000;
#include "step.inc"
    previous_mask=gmask;
    guest_ms+=us/1000;
    if (boost_t0) assert(s_fast_menus && gns < boost_end && t18_hle_q==FAST_FILL_Q);
    else if (t18_hle_q!=16) assert(t18_hle_q==T18G_ROOM_Q && s_fast_menus && !t18link_on() && !s_t18rec);
    if (pic) {
        frames++; draws+=changed; repeats+=repeat;
        if (s_wg_hybrid) assert(pic==s_pic);
        assert(!memcmp(s_ready,pic,sizeof s_ready));
        for (unsigned j=0;j<16384;j++) hash=(hash^pic[j])*16777619u;
        assert(t18g_take_view(&repeat)==NULL);
    }
    if (before!=s_tone_last) {
        uint64_t at=s_tone_q[(s_tone_head-1)&(TONE_Q-1)].ns;
        if (before && at-last_change<1000000ULL) shorts++;
        last_change=at;
        tones+=!!s_tone_last;
    }
    if (!dc_checked && t18g_tone_hz()) {
        tg18_t *t=T;
        uint32_t cmp=TREG(AUD_TMR,12), hz=t18g_tone_hz();
        TREG(AUD_TMR,12)=TREG(AUD_TMR,8)&65535;
        assert(!t18g_tone_hz());
        TREG(AUD_TMR,12)=0;
        assert(!t18g_tone_hz());
        TREG(AUD_TMR,12)=cmp;
        assert(hz==t18g_tone_hz());
        dc_checked++;
    }
}
static uint8_t keys[201000];
static unsigned pos;
static void rest(int ms) {pos+=ms; assert(pos<=sizeof keys);}
static void both(int k,int n) {while(n--){memset(keys+pos,k,100);rest(600);}}
static void key(int a,int b) {(void)b; both(a,1);}
static void audio_power(bool on) {s_audio_open=on;}
#ifndef WG_AUDIO_DRIVER
static void esp_codec_dev_write(int device,const int16_t *pcm,size_t bytes)
{
    assert(device && bytes==2*AUDIO_CHUNK);
    for(unsigned i=0;i<AUDIO_CHUNK;i++) {
        unsigned a=abs((int)pcm[i]);
        if (a>peak) peak=a;
        clips+=a>=32767;
        nonzero+=a!=0;
        played++;
    }
    vTaskDelay(1000*AUDIO_CHUNK/AUDIO_RATE);
}
static void vTaskDelay(unsigned ms)
{
    for(unsigned i=0;i<ms;i+=2) step(keys[guest_ms],2000);
}
#endif
static void tools(void)
{
    printf("room=%d away=%d display=%d stage=%d sleep=%d age=%d offset=%u\n",
       t18g_ram_rd(t18g_home_byte()),t18g_away(),t18g_screen_on(),eg_read(0x52,1),
       t18g_sleep_state(),eg_read(0x1c,4),t18g_age_sec_off());
    assert(t18g_param_addr() && eg_read(0x52,1)==1);
    int original=eg_read(0x20,2);
    radio=true;
    t18_pet_job((void*)(uintptr_t)124);
    assert(!t18_job_ok && eg_read(0x20,2)==original);
    radio=false;
    t18_pet_job((void*)(uintptr_t)65537);
    assert(!t18_job_ok && eg_read(0x20,2)==original);
    t18_pet_job((void*)(uintptr_t)65536);
    assert(t18_job_ok && eg_read(0x20,2)==65535);
    t18_pet_job((void*)(uintptr_t)1);
    assert(t18_job_ok && !eg_read(0x20,2));
    eg_write(0x05,2,1); eg_write(0x11,3,1);
    t18_pet_job(NULL);
    assert(t18_job_ok && eg_read(5,1)==6 && eg_read(0x11,1)==30);
    assert(t18g_snapshot() && t18g_write_snapshot("check.sav"));
    static uint8_t ram[T18_SRAM_SIZE];
    t18g_ram_copy(ram);
    eg_write(0x20,77,2);
    assert(t18g_load("check.sav") && !memcmp(ram,t18_sram,sizeof ram) && !t18g_cow_fails());
    saved++;
    /* The timed setup can select midnight on the English edition.
     * Supply a daytime RTC, as the board does with CLOCK SYNC. */
    t18g_set_time(2026,12,20,12,0,0);
    for (int i=0;i<1200;i++) step(0,2000);
    int age=eg_read(0x1c,4);
    eg_write(0x1c,60,4);
    assert(!ezgrow_eligible(1) && ezgrow_why==6 && eg_read(0x1c,4)==60);
    eg_write(0x1c,age,4);
    ezgrow_arm_job((void*)(uintptr_t)1);
    assert(ezgrow_state()==EG_ARMED);
    t18_pet_job((void*)(uintptr_t)124);
    assert(!t18_job_ok && eg_read(0x20,2)==0);
    for(int i=0;i<35000 && eg_read(0x52,1)!=2;i++) step(0,2000);
    printf("snapshot=%u stage=%d age=%d grow=%d reason=%d\n",saved,eg_read(0x52,1),eg_read(0x1c,4),ezgrow_state(),ezgrow_why);
    assert(eg_read(0x52,1)==2);
    for (int stage=2;stage<=4;stage++) {
        int wait=0;
        for (;wait<50000;wait++) {
            if (ezgrow_state()==EG_IDLE && t18g_ram_rd(t18g_home_byte())==1 &&
                t18g_screen_on() && t18g_sleep_state()<2) break;
            step(wait>=13500 && wait%600<50 ? 2:0,2000);
        }
        printf("ready after %d ms stage=%d room=%d away=%d sleep=%d display=%d age=%d flags=%d call=%d\n",wait*2,eg_read(0x52,1),t18g_ram_rd(t18g_home_byte()),t18g_away(),t18g_sleep_state(),t18g_screen_on(),eg_read(0x1C,4),eg_read(0x16,1),eg_read(0x0c,1));
        assert(wait<50000 && eg_read(0x52,1)==stage);
        t18_pet_job(NULL);
        assert(t18_job_ok && eg_read(0x11,1)==(stage>=4?100:30));
#ifdef WG_STAGE_SAVE
        if (stage==2 || stage==3) {
            assert(t18g_snapshot() && t18g_write_snapshot(stage==2 ? "child.sav" : "teen.sav"));
        }
#endif
        if(stage==4) {assert(!ezgrow_eligible(4)); break;}
        ezgrow_arm_job((void*)(uintptr_t)stage);
        assert(ezgrow_state()==EG_ARMED);
        for(int i=0;i<35000 && eg_read(0x52,1)!=stage+1;i++) step(0,2000);
        printf("grow to %d age=%d state=%d reason=%d\n",eg_read(0x52,1),eg_read(0x1c,4),ezgrow_state(),ezgrow_why);
        assert(eg_read(0x52,1)==stage+1);
    }
}
int main(int argc,char **argv)
{
    setbuf(stdout,NULL);
    static uint8_t rom[8388608];
    const uint8_t *blk[128];
    assert(argc==3);
    FILE *f=fopen(argv[1],"rb");
    assert(f && fread(rom,1,sizeof rom,f)==sizeof rom);
    fclose(f);
    for(int i=0;i<128;i++) blk[i]=rom+i*65536u;
    assert(t18g_open(blk,NULL));
    t18g_set_cpu_k(4); t18g_set_native_rate(40); t18g_set_draw_mode(2);
    t18_hle_q=t18_fp_q=16;
    s_fast_menus=!strcmp(argv[2],"fast");
    rest(14000);both(2,1);both(1,10);both(2,4);rest(1500);
    key(0,1);both(2,2);rest(1000);key(0,1);both(2,9);rest(4000);
    both(2,18);rest(5000);both(2,6);rest(104000);both(2,1);rest(3000);
    both(2,1);rest(5000);both(2,1);rest(25000);both(2,1);rest(4000);
    assert(pos==200100);
    audio_task(NULL);
    printf("%s %d ms frames=%u changed=%u repeats=%u hash=%08x buttons=%u flash=%u\n",
        argv[2],guest_ms,frames,draws,repeats,hash,boosts,sv_boosts);
    printf("PCM samples=%u peak=%u clipped=%u tones=%u short=%u waits=%u starved=%u full=%u\n",
        played,peak,clips,tones,shorts,s_t18_note_waits,t18_audio_starved,t18_audio_full);
    assert(nonzero>10000 && dc_checked && !clips && !shorts && !t18_audio_full && !t18_audio_starved);
    assert(frames && (s_fast_menus ? boosts>0 : !boosts));
    tools();
    t18g_close();
    return 0;
}
