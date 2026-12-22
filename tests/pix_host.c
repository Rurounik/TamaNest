// SPDX-License-Identifier: GPL-3.0-or-later
// Host test. No hardware, ROM, save or photo is included.
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "pix_cart.h"
#include "pix_pcm.h"
#include "pix_colour.h"
#include "pix_keys.h"
#include "pix_timing.h"
#include "pix_diag.h"

static void controls(void) {
    PxKeys k={0};
    assert(!px_keys(&k,4,0,100,2000));
    assert(px_keys(&k,0,0,10100,2000)==4 && !k.menu);
    assert(!px_keys(&k,0,0,110000,2000));
    assert(!px_keys(&k,4,0,200000,2000));
    assert(!px_keys(&k,4,0,2199999,2000) && !k.menu);
    assert(!px_keys(&k,4,0,2200000,2000) && k.menu);
    assert(!px_keys(&k,0,0,2201000,2000));
    for (int first=1;first<=2;first++) {
        k=(PxKeys){0};
        assert(!px_keys(&k,first,0,0,2000));
        assert(!px_keys(&k,3,0,10000,2000));
        assert(px_keys(&k,3,0,46000,2000)==8);
        assert(px_keys(&k,first,0,60000,2000)==8);
        assert(!px_keys(&k,0,0,200000,2000));
    }
    k=(PxKeys){0};
    assert(!px_keys(&k,3,0,0,2000));
    assert(px_keys(&k,7,0,19000,2000)==7);
    assert(px_keys(&k,4,0,2300000,2000)==7 && !k.menu);
    for(int y=0;y<480;y++) for(int x=0;x<480;x++){
        unsigned m=px_zone(x,480);
        assert(m==1u<<(x/160));
        int swatch=px_swatch(x,y);
        assert(swatch==(y<48 && x>=60 && x<420?(x-60)/72:-1));
        assert(px_swatch(x,480)==-1);
    }
    k=(PxKeys){0};
    for(unsigned i=0;i<15;i++) {
        unsigned expected=1u<<(i/5);
        assert(px_gesture(PX_RIGHT,i)==expected);
        assert(px_gesture(PX_LEFT,14-i)==expected);
        assert(px_keys(&k,0,expected,i*8000,2000)==expected);
    }
    assert(px_crossed(1,4) && px_crossed(4,1) && !px_crossed(2,4));
    assert(!px_keys(&k,0,0,500000,2000));
    assert(px_keys(&k,0,4,510000,2000)==4);
    assert(px_keys(&k,0,4,4000000,2000)==4 && !k.menu);

    // A/B debounce, release, and live camera's wider chord interval.
    k=(PxKeys){0};
    assert(!px_keys(&k,1,0,0,2000));
    assert(!px_keys(&k,1,0,15999,2000));
    assert(px_keys(&k,1,0,16000,2000)==PIX_BUTTON_A);
    assert(!px_keys(&k,0,0,56000,2000));
    k=(PxKeys){.camera=true};
    assert(!px_keys(&k,2,0,0,2000));
    assert(!px_keys(&k,2,0,32000,2000));
    assert(!px_keys(&k,3,0,33000,2000));
    assert(px_keys(&k,3,0,69000,2000)==PIX_SHUTTER);
    PxNav nav={0};
    for(int i=0;i<150;i++)
        assert(px_nav_key(&nav,PX_TOUCH_PAD|PIX_BUTTON_A,PX_NAV_ICONS)==1 && !nav.burst);
    assert(!px_nav_key(&nav,0,0));
    for(int i=0;i<150;i++)assert(px_nav_key(&nav,1,0)==1 && !nav.burst);
    assert(!px_nav_key(&nav,0,0));
    for(int i=0;i<150;i++)assert(px_nav_key(&nav,2,PX_NAV_LETTERS)==2);
    assert(!px_nav_key(&nav,0,0));
    for(int i=0;i<150;i++){
        unsigned key=px_nav_key(&nav,1,i<35?PX_NAV_LETTERS:PX_NAV_NONE);
        assert(key==(unsigned)(i<PX_NAV_WIDTH));
    }
    assert(!px_nav_key(&nav,0,0));
    assert(px_nav_key(&nav,1,PX_NAV_ICONS)==1);
    assert(px_nav_key(&nav,PIX_SHUTTER,0)==PIX_SHUTTER);
    assert(px_nav_key(&nav,7,0)==7);
    PxPcm q={0};
    int16_t src[PX_PCM_CAP],dst[256];
    for(int i=0;i<PX_PCM_CAP;i++)src[i]=(int16_t)(i*2-4096);
    assert(px_pcm_write(&q,src,128)==128);
    assert(px_pcm_read(&q,dst,256,100)==0 && !dst[10]);
    assert(px_pcm_write(&q,src+128,PX_PCM_CAP-128)==PX_PCM_CAP-128);
    assert(!px_pcm_write(&q,src,1));
    assert(px_pcm_read(&q,dst,256,50)==256 && dst[20]==src[20]/2);
    assert(px_pcm_write(&q,src,256)==256);
    px_pcm_clear(&q);
    assert(px_pcm_read(&q,dst,256,100)==0 && !dst[0]);
    assert(px_pcm_write(&q,src,PX_PCM_START)==PX_PCM_START);
    assert(px_pcm_read(&q,dst,256,100)==256 && !memcmp(dst,src,sizeof dst));
}

static void video_and_metrics(void) {
    PxPace v={0};
    unsigned shown=0;
    for(unsigned i=0;i<750;i++){
        const int64_t t=1000000LL*i/75;
        if(px_draw_due(&v,t,0)){px_draw_commit(&v,t);shown++;}
    }
    assert(shown==600);
    assert(px_sound_first(&v,v.last+34000,16000,500));
    assert(!px_sound_first(&v,v.last+50000,16000,500));
    assert(!px_sound_first(&v,v.last+34000,16000,1200));
    assert(px_sound_first(&v,v.last+34000,10000,0));
    assert(!px_sound_first(&v,v.last+34000,3500,0));
    assert(px_sound_first(&v,v.last+20000,4100,420));
    assert(!px_sound_first(&v,v.last+20000,4100,530));
    int16_t silent[427]={0};
    unsigned skip;
    assert(!px_nav_spare(500000,10000));
    assert(px_nav_spare(1000000,100)==550000);
    assert(px_menu_credit(silent,427,(PixPulse){0},2100,550000,&skip)==550000 && skip==234);
    assert(!px_menu_credit(silent,427,(PixPulse){0},1000,550000,&skip) && !skip);
    assert(!px_menu_credit(silent,427,(PixPulse){.period=40},2100,550000,&skip) && !skip);
    silent[426]=-1;
    assert(!px_menu_credit(silent,427,(PixPulse){0},2100,550000,&skip) && !skip);
    PxPcm pressure={0};
    int16_t rest[PX_PCM_START]={0},block[PX_BLOCK];
    assert(px_pcm_write(&pressure,rest,PX_PCM_START)==PX_PCM_START);
    pressure.pressure=1;
    assert(px_pcm_play(&pressure,block,PX_BLOCK,100)==PX_BLOCK);
    assert(pressure.boost==96 && !pressure.pressure);
    px_pcm_clear(&pressure);
    assert(!px_pcm_play(&pressure,block,PX_BLOCK,100) && !pressure.boost);
    PxView sensor={.recent=44};
    assert(px_sensor_rate(&sensor,0,false)==4);
    assert(px_sensor_rate(&sensor,0,true)==2);
    assert(px_sensor_rate(&sensor,PIX_SHUTTER,true)==4);
    for(unsigned n=0;n<80;n++)assert(px_sensor_rate(&sensor,0,true)==4);
    sensor.recent=0;
    assert(px_sensor_rate(&sensor,0,true)==4 && !sensor.pressure);
    v=(PxPace){0};shown=0;
    for(unsigned i=0;i<750;i++){
        const int64_t t=1000000LL*i/75;
        if(!(i&1) && px_draw_due(&v,t,0)){px_draw_commit(&v,t);shown++;}
    }
    assert(shown==375);
    px_draw_commit(&v,20000000);
    assert(!px_draw_due(&v,20021000,25000) && px_draw_due(&v,20034000,25000));
    PxPcm q={0}; PxReport d={0};
    px_meter_start(&d,&q,2000,5);
    d.curr.ticks=225;d.curr.draws=180;d.displayed=150;
    q.extended=640;q.restored=512;
    d.panel_max=4200;q.dropped=16;q.underruns=3;q.audible_gaps=1;
    px_meter_finish(&d,&q,3002000,7);
    char line[320];
    px_row_text(line,sizeof line,&d.latest,d.total);
    assert(d.total==1 && !d.panel_max && d.latest.blit_us==4200);
    assert(strstr(line,"speed=100%") && strstr(line,"updates=50.0"));
    assert(strstr(line,"empty=3 gaps=1 drop=16 pages=2"));
    assert(strstr(line,"hold_ms=20 trim_ms=16"));
    d.curr.ticks=225;px_meter_finish(&d,&q,6002000,7);
    assert(!d.latest.extended && !d.latest.restored);
    assert(strstr(line,"cam=0 nav_ms=0 key_us=0"));
    assert(!d.latest.gaps && !d.latest.shorts && !d.latest.lost && !d.latest.sent);
}

static void audio_profiles(void) {
    int16_t src[PX_PCM_START],voice[4][PX_BLOCK],out[PX_BLOCK];
    for(unsigned i=0;i<PX_PCM_START;i++)src[i]=(i%40<4)?14400:-1600;
    for(unsigned mode=0;mode<4;mode++) {
        PxPcm q={0};
        assert(px_pcm_write(&q,src,PX_PCM_START)==PX_PCM_START);
        assert(px_pcm_play_mode(&q,voice[mode],PX_BLOCK,100,mode)==PX_BLOCK);
        for(unsigned j=0;j<PX_BLOCK;j++)assert(abs(voice[mode][j])<=30000);
        for(unsigned prev=0;prev<mode;prev++)assert(memcmp(voice[mode],voice[prev],sizeof out));
        assert(px_pcm_play_mode(&q,out,PX_BLOCK,0,mode)==PX_BLOCK);
        for(unsigned j=0;j<PX_BLOCK;j++)assert(!out[j]);
        px_pcm_clear(&q);
        assert(!px_pcm_play_mode(&q,out,PX_BLOCK,100,mode));
        assert(px_pcm_write(&q,src,PX_PCM_START)==PX_PCM_START);
        assert(px_pcm_play_mode(&q,out,PX_BLOCK,100,mode)==PX_BLOCK);
        assert(!memcmp(out,voice[mode],sizeof out));
    }
    assert(!memcmp(voice[0],src,sizeof out));
    PxPcm q={0};px_pcm_write(&q,src,PX_PCM_START);
    assert(px_pcm_play(&q,out,PX_BLOCK,100)==PX_BLOCK && !memcmp(out,voice[2],sizeof out));
}

static void sound_timing(void) {
    // Guest produces alternating 426/427 sample blocks. The codec takes
    // exactly 256 every 8 ms, even when the producer has to catch up.
    PxPcm q={0};
    int16_t wave[640],out[256];
    unsigned prod=0,upto=0,blocked=0;
    for(unsigned ms=0;ms<45000;ms++){
        if(ms%700==350)blocked=ms+50;
        while(ms>=blocked && prod*1000/75<=ms){
            unsigned sum=(prod+1)*32000/75,n=sum-upto;
            for(unsigned i=0;i<n;i++)wave[i]=((upto+i)%40<4)?14400:-1600;
            assert(px_pcm_write(&q,wave,n)==n);
            prod++;upto=sum;
        }
        if(ms%8==0) {
            unsigned n=px_pcm_play(&q,out,256,100);
            if(ms>=64)assert(n==256);
            for(int i=0;i<256;i++)assert(out[i]>-30000 && out[i]<30000);
        }
    }
    assert(q.playing && !q.dropped && !q.underruns && !q.audible_gaps);
    for(int i=0;i<100 && q.playing;i++)px_pcm_play(&q,out,256,100);
    assert(!q.playing && q.underruns==1 && q.audible_gaps==1 && !out[255]);
    for(int i=0;i<4;i++)assert(px_pcm_write(&q,wave,420)==420);
    assert(px_pcm_play(&q,out,256,100)==0);
    for(int i=0;i<2;i++)assert(px_pcm_write(&q,wave,420)==420);
    assert(px_pcm_play(&q,out,256,100)==256 && !out[0]);
    assert(px_pcm_play(&q,out,256,0)==256);
    for(unsigned i=0;i<256;i++)assert(out[i]==0);
    px_pcm_clear(&q);
    assert(!px_pcm_play(&q,out,256,100));
    for(unsigned i=0;i<256;i++)assert(out[i]==0);
    // Fast wake after the codec has been off. Discard only startup zeros.
    int16_t wake[5000]={0};wake[2600]=14400;
    assert(px_pcm_write(&q,wake,5000)==5000);
    assert(px_pcm_read(&q,out,256,100)==256 && out[0]==14400);
    q=(PxPcm){.read=UINT32_MAX-37,.write=UINT32_MAX-37};
    for(int i=0;i<5;i++)assert(px_pcm_write(&q,wave,420)==420);
    assert(px_pcm_read(&q,out,256,100)==256 && !memcmp(out,wave,sizeof out));
    puts("PIX3: 600/750 display slots, 45 s PCM with 50 ms stalls, recovery, USB counters OK");
}

// The same 10% duty cycle as the toy. This particular pitch has 40 samples
// per period, so a duplicate or a missing sample fails the phase check.
static int16_t square(unsigned index) {return index%40<4?14400:-1600;}
static PixPulse next_pulse(unsigned index) {return (PixPulse){40,36,(index+36)%40,1};}

static void timer_bridge(void) {
    PxPcm q={0};
    int16_t src[4200],out[PX_BLOCK],ref[PX_BLOCK];
    for(unsigned i=0;i<4200;i++)src[i]=square(i);
    // No underruns or extra silence during ordinary playback.
    unsigned index=0,total=0;
    for(unsigned ms=0;ms<3000;ms++){
        if(index*1000/75<=ms){
            unsigned next=(index+1)*32000/75, n=next-total;
            for(unsigned j=0;j<n;j++)src[j]=square(total+j);
            assert(px_pcm_push(&q,src,n,next_pulse(next))==n);
            total=next;index++;
        }
        if(ms%8==0)px_pcm_play(&q,out,PX_BLOCK,100);
    }
    assert(q.playing && !q.extended && !q.restored && !q.underruns);

    // Stall across a ring wrap, then resume mid-cycle. Check every raw
    // sample through the splice independently of the USB counters.
    for(unsigned wait=1;wait<=9;wait++) {
        q=(PxPcm){.read=UINT32_MAX-11,.write=UINT32_MAX-11};
        unsigned count=PX_PCM_START+37;
        for(unsigned i=0;i<4200;i++)src[i]=square(i);
        assert(px_pcm_push(&q,src,count,next_pulse(count))==count);
        unsigned played=0;
        for(unsigned i=0;i<wait+8;i++){
            assert(px_pcm_read(&q,out,PX_BLOCK,100)==PX_BLOCK);
            for(unsigned j=0;j<PX_BLOCK;j++)assert(out[j]==square(played++));
        }
        assert(q.held && q.underruns==1 && q.extended==played-count);
        assert(px_pcm_push(&q,src+count,1800,next_pulse(count+1800))==1800);
        for(unsigned i=0;i<6;i++){
            assert(px_pcm_read(&q,out,PX_BLOCK,100)==PX_BLOCK);
            for(unsigned j=0;j<PX_BLOCK;j++)assert(out[j]==square(played++));
        }
        assert(!q.held && !(q.extended%40) && !q.dropped);
    }
    // A stopped timer can leave a nonzero fractional sample. The next
    // block must contain only the natural filter tail, never the old pitch.
    q=(PxPcm){0};src[PX_PCM_START-1]=-788;
    assert(px_pcm_push(&q,src,PX_PCM_START,(PixPulse){.step=6000})==PX_PCM_START);
    for(unsigned i=0;i<9;i++)assert(px_pcm_play(&q,out,PX_BLOCK,100)==PX_BLOCK);
    for(unsigned j=160;j<PX_BLOCK;j++)assert(out[j]==0);
    assert(!q.extended && !q.audible_gaps && q.underruns==1);
    // Only silence may be shortened. Keep even a one-sample attack.
    q=(PxPcm){.playing=true,.quiet=2*PX_REST};
    memset(src,0,sizeof src);src[800]=2418;
    assert(px_pcm_write(&q,src,4200)==4200);
    assert(px_pcm_read(&q,out,PX_BLOCK,100)==PX_BLOCK && q.restored==PX_BLOCK);
    assert(px_pcm_read(&q,out,PX_BLOCK,100)==PX_BLOCK && q.restored==PX_BLOCK);
    assert(px_pcm_read(&q,out,PX_BLOCK,100)==PX_BLOCK && out[32]==2418);

    // Loss of the producer must fade to silence and stay silent.
    q=(PxPcm){0};
    for(unsigned i=0;i<4200;i++)src[i]=square(i);
    assert(px_pcm_push(&q,src,2048,next_pulse(2048))==2048);
    for(unsigned i=0;i<30;i++)px_pcm_play(&q,out,PX_BLOCK,100);
    assert(!q.playing && q.extended==PX_MAX_HOLD && q.audible_gaps==1);
    for(unsigned j=0;j<PX_BLOCK;j++)assert(!out[j]);

    // During a pause the epoch invalidates all pending notes, including
    // a sustained one. A muted codec must produce exact digital silence.
    assert(px_pcm_push(&q,src,2560,next_pulse(2560))==2560);
    for(unsigned i=0;i<11;i++)px_pcm_play(&q,out,PX_BLOCK,0);
    assert(q.held);
    for(unsigned j=0;j<PX_BLOCK;j++)assert(!out[j]);
    px_pcm_clear(&q);
    assert(px_pcm_play(&q,out,PX_BLOCK,100)==0 && !q.held);
    for(unsigned j=0;j<PX_BLOCK;j++)assert(!out[j]);

    // Non-integral periods at 96 and 162 MHz. Splitting a continuation
    // over codec requests must keep phase and not consult the live CPU.
    for(unsigned step=6000;step<=10125;step+=4125){
        PixPulse p={183360,164880,122114,step};
        pix_audio_continue(&p,0,ref,PX_BLOCK);
        pix_audio_continue(&p,0,out,113);
        pix_audio_continue(&p,113,out+113,PX_BLOCK-113);
        assert(!memcmp(ref,out,sizeof ref));
    }
    puts("PIX3: PWM phase, stop, recovery, codec mute, flush and bound OK");
}

static void bad_media(void) {
    PxCart *c=NULL;
    const char *f="empty.bin";
    assert(px_header(0x37434e53,8388608) && !px_header(0x37434e53,64));
    assert(!px_header(0x73704750,8388608) && !px_id(0));
    assert(px_open(&c,f,0,"tmp.sav",32000,0)==PX_UNKNOWN && !c);
    FILE *b=fopen(f,"wb");assert(b);
    assert(fwrite("SNC7320A",1,8,b)==8 && !fclose(b));
    assert(px_open(&c,f,PX_FP_PARTY,"tmp.sav",32000,0)==PX_UNKNOWN);
    px_close(c);
    assert(!truncate(f,PIX_FLASH_BYTES));
    for(int i=0;i<3;i++) {
        assert(px_open(&c,f,PX_FP_WAVE2,"tmp.sav",32000,0)==PX_UNKNOWN);
        px_close(c);
    }
    assert(access("tmp.sav",F_OK)!=0);
    remove(f);
}

static PxCart *game;
static uint32_t fp;
static const int64_t start=1794000000;
static const char *image;
static const char *save="game.sav";
static uint16_t screen[PIX_H*PIX_W];
static unsigned sound,frames,off,woke,selected;
static bool lit=true;
static PxView camera={.selected=-1};

static void open_game(void) {
    static uint32_t use,mem[11*1024];
    // Switch allocation layouts on every resume. The backing block
    // may contain data from the previous title when a session starts.
    memset(mem,0xa5,sizeof mem);
    if((++use)&1)assert(px_open_with_ram(&game,image,fp,save,32000,start,mem,sizeof mem)==PX_OK);
    else assert(px_open(&game,image,fp,save,32000,start)==PX_OK);
    assert(px_id(fp)==pix_rom_id());
    if(camera.selected>=0)px_solid(game,px_colours[camera.selected]);
    else px_chart(game);
}

static void resume_test(void) {
    uint16_t before[PIX_H*PIX_W];
    pix_picture565(before);
    int64_t clock=pix_clock();
    assert(px_save(game,start));
    assert(pix_flash_dirty(0)==-1);
    px_close(game);open_game();
    assert(clock==pix_clock() && pix_power()==lit);
    pix_picture565(screen);
    assert(!memcmp(screen,before,sizeof before));
}

static void play(int mask,unsigned length) {
    int16_t pcm[640];
    while(length--) {
        unsigned trigger=px_view_step(&camera);
        if(trigger)selected++;
        assert(px_frame(game,mask|trigger)==PX_OK);
        if(pix_power()!=lit) {
            lit=!lit;
            if(lit)woke++;else off++;
        }
        int n=pix_audio(pcm,640);
        assert(n>=0 && n<=640);
        for(int j=0;j<n;j++)if(pcm[j])sound++;
        if(++frames%2==0 && !pix_picture_same())pix_picture565(screen);
        assert(px_status(game)==PX_OK);
        assert(!pix_stat(PIX_STAT_RAM_PAGES_LOST));
        if(frames==106 || frames==852 || frames==2364 || frames==10300 || frames==13809)
            resume_test();
    }
}

static void tap(int key,unsigned delay) { play(key,8);play(0,delay); }

static void hold_test(unsigned kind) {
    // Send identical two-second holds directly and through the physical
    // key adapter. Count actual response sounds in the two Sonix games.
    pix_picture565(screen);
    assert(kind==PX_NAV_LETTERS ? pix_letter_menu() : pix_icon_menu());
    assert(px_save(game,start));
    for(unsigned enabled=0;enabled<=1;enabled++) {
        PxNav nav={0};
        unsigned beeps=0,tone=0;
        for(unsigned t=0;t<240;t++) {
            int16_t samples[640];
            unsigned pad=t>=40 && t<190 ? PIX_BUTTON_A : 0;
            unsigned scene=pix_letter_menu()?PX_NAV_LETTERS:pix_icon_menu()?PX_NAV_ICONS:0;
            unsigned keys=px_nav_key(&nav,pad,enabled?scene:PX_NAV_NONE);
            assert(px_frame(game,keys)==PX_OK);
            int n=pix_audio(samples,640),sound_on=0;
            for(int i=0;i<n;i++)if(samples[i]){sound_on=1;break;}
            if(t>=40 && sound_on && !tone)beeps++;
            tone=sound_on;
            if(!(t&1) && !pix_picture_same())pix_picture565(screen);
        }
        assert(beeps==(enabled?6u:0u));
        px_close(game);open_game();pix_picture565(screen);
    }
    printf("PIX6 %s: held A, native 0, fast 6 responses in 150 guest ticks plus release\n",
           kind==PX_NAV_LETTERS?"letters":"icons");
}
static void nest_features(void) {
    PixPet pet;
    uint16_t sprite[64*64];
    uint8_t w=0,h=0;
    pix_picture565(screen);
    assert(pix_pet(&pet) && pet.stage==1 && pet.awake);
    assert(pix_portrait(sprite,0xf81f,&w,&h));
    assert(w>7 && h>7 && w<=64 && h<=64);
    int ink=0;
    for(unsigned j=0;j<w*h;j++) ink+=sprite[j]!=0xf81f;
    assert(ink>=40 && ink<w*h);
    const int64_t clock=pix_clock();
    assert(!pix_tool(PIX_POINTS,100000));
    assert(pix_tool(PIX_POINTS,54321));
    assert(pix_tool(PIX_CARE,0) && pix_pet(&pet));
    assert(pet.points==54321 && pet.food==6 && pet.happy==30 && pet.happy_max==30);
    assert(pix_clock()==clock);
    remove("copy.sav");
    assert(!px_export(game,save,start));
    assert(px_export(game,"copy.sav",start));
    assert(!px_export(game,"copy.sav",start));
    assert(pix_tool(PIX_GROW,0) && !pix_tool(PIX_GROW,0));
    assert(pix_clock()==clock && pix_pet(&pet) && pet.remaining==1);
    play(0,240);
    assert(pix_pet(&pet) && pet.stage==2 && pet.remaining>1);
    px_close(game);
    const char *primary=save;
    save="copy.sav";
    open_game();
    assert(pix_clock()==clock && pix_pet(&pet) && pet.points==54321 && pet.stage==1);
    int64_t offset;
    pix_rtc_get(NULL,&offset);
    int64_t day=((clock+offset)/PIX_TICKS_PER_SECOND)/86400;
    assert(pix_sync_time(11*3600));
    pix_rtc_get(NULL,&offset);
    assert(pix_clock()==clock && (clock+offset)/PIX_TICKS_PER_SECOND==day*86400+11*3600);
    pix_restart();
    assert(pix_power() && pix_clock()==clock && !pix_pet(&pet));
    assert(!pix_tool(PIX_CARE,0));
    play(0,50);
    px_close(game);
    remove(save);
    save=primary;
    open_game();
    assert(pix_clock()==clock && pix_pet(&pet) && pet.points!=54321);
    // Feed -> Fridge after a cold resume. Use the actual A A B B sequence.
    play(0,200);tap(1,58);tap(1,60);
    pix_picture565(screen);
    assert(pix_icon_menu());
    hold_test(PX_NAV_ICONS);
    assert(!pix_room_sprite() && !pix_tool(PIX_GROW,0));
    assert(!pix_portrait(sprite,0xf81f,&w,&h));
    unsigned reads=px_page_reads(game);
    tap(2,118);tap(2,132);
    assert(px_page_reads(game)==reads);
    printf("PIX6: portrait %ux%u, tools, export, restart, RTC and warm Feed/Fridge OK\n",w,h);
}

static void replay(void) {
    // Language, time, short nickname, birthday and favourites. Timing
    // derived from the Tamacube ccheck.py setup replay at 75 Hz.
    remove(save);
    open_game();
    play(0,fp==PX_FP_PARTY?529:700);
    tap(1,37);tap(2,19);
    for(int i=0;i<4;i++)tap(2,24);
    tap(2,23);tap(2,249);tap(2,36);
    hold_test(PX_NAV_LETTERS);
    tap(2,36);tap(1,33);
    for(int i=0;i<7;i++)tap(1,31);
    tap(1,75);tap(2,41);tap(2,77);
    tap(2,750);
    assert(camera.recent && pix_stat(PIX_STAT_CAMERA_FRAMES));
    px_pick(game,&camera,fp==PX_FP_PARTY?1:2,true);
    play(0,448);
    assert(selected==12);
    static const unsigned waits[]={297,301,300,299,304,603,551,480,362,595,600};
    for(unsigned i=0;i<sizeof waits/sizeof waits[0];i++)tap(2,waits[i]);
    assert(pix_flash_dirty(0)>=0);
    play(0,7500);
    assert(off && woke && sound>1000);
    const int dirty=pix_flash_dirty(0);
    remove("dirty.sav");
    assert(dirty>=0 && px_export(game,"dirty.sav",start));
    assert(pix_flash_dirty(0)==dirty && !remove("dirty.sav"));
    resume_test();
    nest_features();

    // A failed write leaves the committed save intact.
    assert(!mkdir("game.sav.pxt",0700));
    assert(!px_save(game,start));
    assert(!rmdir("game.sav.pxt"));
    px_close(game);
    // Simulate a power loss between the two FAT renames.
    assert(!rename(save,"game.sav.pxo"));
    open_game();px_close(game);
    assert(access(save,F_OK)==0);
    FILE *bad=fopen(save,"r+b");assert(bad);
    assert(!fseek(bad,32,SEEK_SET));
    int byte=fgetc(bad);assert(byte!=EOF && !fseek(bad,32,SEEK_SET));
    assert(fputc(byte^1,bad)!=EOF && !fclose(bad));
    assert(px_open(&game,image,fp,save,32000,start)==PX_SAVE);
    px_close(game);
    remove(save);
    printf("PIX %08x: %u frames, %u sleep(s), %u wake(s), %u nonzero samples\n",
           fp,frames,off,woke,sound);
}
int main(int argc,char **argv) {
    if(argc==2 && !strcmp(argv[1],"pcm")){timer_bridge();return 0;}
    if(argc==1) {controls();audio_profiles();video_and_metrics();sound_timing();bad_media();return 0;}
    assert(argc==3);
    image=argv[1];
    fp=!strcmp(argv[2],"party") ? PX_FP_PARTY : PX_FP_WAVE2;
    replay();
    return 0;
}
