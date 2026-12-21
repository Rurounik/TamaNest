#define main mix_local_driver
#include "mix_local.c"
#undef main
#include "mix_pet.h"
#ifdef MIX_PRESSURE_TEST
#include "mix_now.h"
#endif
static bool s_t18, s_vlcd_direct, s_present_on=true, radio;
static int s_time_warp=1;
static int64_t now_us;
static int64_t esp_timer_get_time(void) { return now_us; }
#define t18link_on() radio
#define mix_now_busy() radio
#define t18g_param_rd(...) (abort(),-1)
#define t18g_param_wr(...) abort()
#define t18g_param_addr() 0
#define t18g_age_sec_off() 0
#define t18g_home_byte() 0
#define t18g_ram_rd(...) 0
#define t18g_away() 0
#define t18g_screen_on() 0
#define t18g_ble_discoverable() 0
#define t18g_sleep_state() 0
typedef struct { int pts; } CareInfo;
#define care_find(...) NULL
#define care_p(...) ((uint8_t*)NULL)
#include "grow.inc"

static void pwm(unsigned a,unsigned b)
{
    periph_write8(&guest,0x301186,a);
    periph_write8(&guest,0x301187,a>>8);
    periph_write8(&guest,0x301188,b);
    periph_write8(&guest,0x301189,b>>8);
}
void radio_check_cancel(void);
void radio_start(void);
void radio_config(unsigned period,unsigned after);
void radio_begin_tick(void);
void radio_poll(int i,bool uart);
bool radio_pending(int i);
void radio_send(int i,uint8_t b);
int radio_receive(int i,uint8_t *b);
void radio_finish(void);
static void audio(void)
{
    tc_profile_mix(&guest.dev);
    begin();
    assert(!mix_identify(&guest));
    periph_write8(&guest,0x301181,4);
    periph_write8(&guest,0x301180,1);
    pwm(2000,1000); assert(!periph_tone_hz(&guest));
    pwm(1421,2843); assert(periph_tone_hz(&guest)==659);
    pwm(2000,1000); assert(!periph_tone_hz(&guest));
    pwm(1000,1000); assert(!periph_tone_hz(&guest));
    radio_check_cancel();
    puts("PASS PWM rest, 659 Hz, rest, constant level");
}

static void advance(unsigned ms)
{
    for (;ms>=100;ms-=100) {
        run_ms(100,0);
        now_us+=100000;
        ezgrow_step(100000,0);
    }
}
static void tools(void)
{
    tc_profile_mix(&guest.dev);
    begin();
    mix_pet=mix_identify(&guest);
    assert(mix_pet && !mix_pet_valid(&guest,mix_pet));
    run_ms(9500,0); press(1); press(2); press(2);
    for (int i=0;i<10;i++) press(1); /* 10:00 */
    for (int i=2;i<32;i++) press(2);
    run_ms(76000,0);
    assert(mix_at_home(&guest,mix_pet));
    radio=true; mix_job(NULL); assert(!mix_job_ok && !ezgrow_eligible(1));
    radio=false;
    tc_mix_boost=true;
    press(1);
    tc_mix_boost=false;
    mix_job(NULL); assert(!mix_job_ok);
    press(4); run_ms(1000,0);
    assert(mix_at_home(&guest,mix_pet));
    for (int i=1;i<=3;i++) {
        assert(eg_read(0x52,1)==i);
        mix_job(NULL);
        assert(mix_job_ok && eg_read(5,1)==6 && eg_read(0x11,1)==30);
        mix_job((void *)(uintptr_t)12346);
        assert(mix_job_ok && eg_read(0x20,2)==12345);
        ezgrow_arm_job((void *)(uintptr_t)i);
        assert(ezgrow_state()==EG_ARMED);
        advance(27000);
        fprintf(stderr,"Stage %d to %d, age %d, home %d, job %d\n",i,eg_read(0x52,1),eg_read(0x1c,4),
                mix_room(&guest,mix_pet),ezgrow_state());
        assert(eg_read(0x52,1)==i+1 && ezgrow_state()==EG_IDLE);
    }
    assert(!ezgrow_eligible(4));
    /* Adult photographer scene. Let it finish before another command. */
    for(int i=0;i<35 && !mix_at_home(&guest,mix_pet);i++) { press(2); advance(500); }
    mix_job(NULL);
    assert(mix_job_ok && eg_read(0x11,1)==100);
    guest.a0ram[mix_pet->seconds-3]|=0x20;
    mix_job(NULL); assert(!mix_job_ok);
    puts("PASS EZGOTCHI, EZCARE, three EZGROW transitions and guards");
}

typedef struct {
    Emu e;
    uint16_t gram[GRAM_H][GRAM_W];
    uint8_t ovl[SAVE_POOL_BYTES], q[131072];
    uint8_t *pages[256];
    unsigned rd,wr;
    bool active;
} Unit;
static Unit units[2];
static int side;
static unsigned elapsed;
#ifdef MIX_PRESSURE_TEST
#include "mix_pressure.h"
#endif
static void send_byte(uint8_t b)
{
    Unit *p=&units[!side];
    assert(p->wr<sizeof p->q);
    p->q[p->wr++]=b;
    radio_send(side,b);
}
static int receive_byte(uint8_t *b)
{
    Unit *p=&units[side];
    if (!radio_receive(side,b)) return 0;
    assert(p->rd<p->wr && *b==p->q[p->rd++]);
    return 1;
}
static void step(unsigned ms,int a,int b)
{
    for (unsigned k=0;k<ms;k++,elapsed++) {
        radio_begin_tick();
        for (side=0;side<2;side++) {
            Unit *u=units+side;
            s_emu=&u->e;
            bool uart=tc_mix_ir_enabled(s_emu);
            radio_poll(side,uart);
#ifndef MIX_CONTROL_R23
            tc_mix_reply_pending=uart && radio_pending(side);
#endif
            memcpy(tc_pg_page,u->pages,sizeof u->pages);
            uint8_t keys=side?b:a;
            periph_buttons(s_emu,keys);
            assert(s_emu->btn_mask==keys);
#ifdef MIX_PRESSURE_TEST
            pressure_step(u,uart);
#else
            uint64_t end=s_emu->cycles+30000;
            while (s_emu->cycles<end) {
                uint64_t next=s_emu->cycles+20000;
                assert(!tc_run(s_emu,next<end?next:end));
            }
            periph_rtc_ms(s_emu);
#endif
            memcpy(u->pages,tc_pg_page,sizeof u->pages);
            u->active|=tc_mix_ir_enabled(s_emu);
        }
    }
}
/* A/B/C are normal presses. Digits wait that many seconds, dot waits 200 ms. */
static void actions(const char *keys)
{
    while (*keys) {
        int key=*keys++;
        if (key>='0' && key<='9') run_ms((key-'0')*1000,0);
        else if (key=='.') run_ms(200,0);
        else { run_ms(120,key=='A'?1:key=='B'?2:4); run_ms(420,0); }
    }
}
static uint8_t other[sizeof rom];
static void pair(const char *mode,const uint8_t *peer)
{
    const bool proposal=!strcmp(mode,"proposal");
    const bool item=!strcmp(mode,"item"), second=!strcmp(mode,"second");
    uint32_t reset;
    memcpy(&reset,rom,sizeof reset);
    const bool gift=reset==0x02131190;
    const bool present=second && gift;
    const bool fortune=second && !gift;
    /* Two independent launches, with a separate image for cross-edition tests. */
    for (int i=0;i<2;i++) {
        Unit *u=units+i;
        memset(tc_pg_page,0,sizeof u->pages);
        memset(s_ovl_pool,0,sizeof s_ovl_pool);
        memset(s_gram,0,sizeof s_gram);
        tc_profile_mix(&guest.dev);
        if (i && peer) {
            tc_init(&guest,peer,s_gram,s_ovl_pool,OVL_SLOTS);
            tc_big_erase=pg_big_erase;
            tc_ovl_evict=pg_evict;
        } else begin();
        /* Offset the two initial launches, without editing character data. */
        run_ms(9500+(proposal && i?50:0),0); press(1);
        if (proposal) {
            mix_pet=mix_identify(&guest);
            press(2); press(2);
            for (int k=0;k<10;k++) press(1);
            for (int k=2;k<32;k++) {
                if (i && k==18) press(1);
                press(2);
            }
            run_ms(76000,0);
            for (int j=1;j<=3;j++) {
                mix_job(NULL);
                mix_job((void *)(uintptr_t)12346);
                assert(mix_job_ok);
                ezgrow_arm_job((void *)(uintptr_t)j);
                advance(27000);
                assert(eg_read(0x52,1)==j+1);
                for (int k=0;k<12 && (eg_state!=EG_IDLE || !mix_at_home(&guest,mix_pet)) && j<3;k++)
                    advance(1000);
            }
            for (int j=0;j<35 && !mix_at_home(&guest,mix_pet);j++) { press(2); advance(500); }
            if (gift) actions("2A998"); /* let the invitation finish */
            actions("2AAAAB1B1AAA");
            mix_pet=NULL;
            ezgrow_stop();
        } else if ((item || present) && i==0) {
            mix_pet=mix_identify(&guest);
            actions("BB");
            for (int k=0;k<10;k++) press(1);
            for (int k=2;k<32;k++) press(2);
            run_ms(76000,0);
            mix_job(NULL);
            mix_job((void *)(uintptr_t)12346);
            assert(mix_job_ok);
            ezgrow_arm_job((void *)(uintptr_t)1);
            advance(32000);
            assert(eg_read(0x52,1)==2);
            press(4); run_ms(1400,0);
            /* Gift has an extra invitation scene on the first evolution. */
            if (gift) run_ms(24000,0);
            if (present) actions("AAAAB1B1A");
            else {
                /* Buy an item at Tama Depa, come home and choose Give. */
                actions(gift?"AAAAAABB1..AB3..":"AAAAAAABB1..AB3..");
                int balance=eg_read(0x20,2);
                actions("BB1.AB2BAB3");
                assert(eg_read(0x20,2)<balance);
                actions("C3C7");
                actions("AAAAB1BAAB1BB1AAB");
            }
            mix_pet=NULL;
        } else {
            for (int k=0;k<32;k++) {
                if (i && k==18) press(1);
                press(2);
            }
            run_ms(76000,0);
            for (int k=0;k<4;k++) press(1);
            press(2); run_ms(1200,0); press(2); run_ms(600,0);
            /* The Gift invitation also expects Item Trade > Receive. */
            if (item || present) actions("AABA");
        }
        u->e=guest;
        memcpy(u->pages,tc_pg_page,sizeof u->pages);
        memcpy(u->gram,s_gram,sizeof s_gram);
        memcpy(u->ovl,s_ovl_pool,sizeof s_ovl_pool);
        u->e.lcd.gram=u->gram;
        for (unsigned j=0;j<MIX_SLOTS;j++) u->e.ovl.mem[j]=u->ovl+j*OVL_SIZE;
        for (int b=0;b<128;b++) tc_blk_update(&u->e,b);
        u->e.fw_ptr=NULL; u->e.fw_len=0;
    }
    radio_start();
    tc_mix_tx=send_byte; tc_mix_rx=receive_byte;
    if (fortune) { step(120,1,1); step(500,0,0); }
    unsigned delay=getenv("MIX_DELAY") ? atoi(getenv("MIX_DELAY")) : 0;
    unsigned period=getenv("MIX_PERIOD") ? atoi(getenv("MIX_PERIOD")) : 1;
    unsigned wire=getenv("MIX_WIRE") ? atoi(getenv("MIX_WIRE")) : 2;
    unsigned confirm=getenv("MIX_TAP") ? atoi(getenv("MIX_TAP")) : 1;
    assert(period>0 && period<=100 && confirm>=1 && confirm<=3);
    radio_config(period,delay);
    unsigned gap=getenv("MIX_GAP") ? atoi(getenv("MIX_GAP")) : 1600;
#ifdef MIX_PRESSURE_TEST
    pressure_prepare();
#endif
    step(120,2,2); step(gap,0,0);
#ifdef MIX_PRESSURE_TEST
    budget_live=true;
#endif
    step(120,confirm&1?2:0,confirm&2?2:0);
#ifdef MIX_PRESSURE_TEST
    for (int block=0;block<100;block++) {
        step(1000,0,0);
        if (units[0].active && units[1].active &&
            !tc_mix_ir_enabled(&units[0].e) && !tc_mix_ir_enabled(&units[1].e)) break;
    }
    step(1000,0,0);
    pressure_report(!strcmp(mode,"pair"));
#ifdef MIX_CONTROL_R23
    return;
#endif
#else
    step((proposal?42000:28000)+delay+wire*900+(period>10?(period-10)*750:0),0,0);
#endif
    for (int i=0;i<2;i++) {
        Unit *u=units+i;
        fprintf(stderr,"Guest %d received %u/%u bytes\n",i,u->rd,u->wr);
        assert(u->active && !tc_mix_ir_enabled(&u->e) && !u->e.flash_lost_writes && !u->e.stopped);
        assert(u->rd==u->wr && u->rd>(proposal?70000u:35000u));
    }
    radio_finish();
    printf("PASS %s via simulated ESP-NOW, both links closed\n",proposal?"Propose":fortune?"Fortune":present?"Gift invitation":item?"Item Trade":"Playdate");
}
int main(int argc,char **argv)
{
    if (argc==1) { audio(); return 0; }
    assert(argc==3 || (argc==4 && !strcmp(argv[2],"pair")));
    FILE *f=fopen(argv[1],"rb");
    assert(f && fread(rom,1,sizeof rom,f)==sizeof rom);
    fclose(f);
    if (argc==4) {
        f=fopen(argv[3],"rb");
        assert(f && fread(other,1,sizeof other,f)==sizeof other && fgetc(f)==EOF);
        fclose(f);
    }
    if (!strcmp(argv[2],"tools")) tools(); else pair(argv[2],argc==4 ? other : NULL);
    return 0;
}
