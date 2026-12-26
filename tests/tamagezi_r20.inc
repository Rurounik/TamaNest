// SPDX-License-Identifier: GPL-3.0-or-later
#include "tamagezi_ez.h"
#include "tamagezi_host.h"

/* Run a debit using the EN cartridge's own decimal arithmetic. Never
 * invoke this on a live pet. The test uses a disposable state copy. */
static void wallet_check(const Tgz *home)
{
    Tgz tmp=*home;
    uint8_t *r=tmp.s.ram;
    r[0x32]=10;
    tmp.s.pc=0x7cd2;
    tmp.s.in_irq=tmp.s.wait=0;
    tmp.s.p=0x24;
    tmp.s.budget=0;
    r[0xe1]=0x57; r[0xe2]=0x34; r[0xe3]=0; r[0xe4]=1;
    for (int i=0;i<1000 && tmp.s.pc!=0x7d3f;i++) tgz_run(&tmp,1,0);
    CHECK(tmp.s.pc==0x7d3f && !tmp.fault && !r[0xe0]);
    uint32_t balance;
    CHECK(tgz_ez_balance(&tmp,&balance)==TGZ_EZ_OK && balance==119999);
}

static void tools_checks(const Tgz *home)
{
    game=*home;
    uint8_t *r=game.s.ram;
    CHECK(tgz_ez_ready(&game)==TGZ_EZ_OK);
    uint32_t v=0;
    CHECK(tgz_ez_balance(&game,&v)==TGZ_EZ_OK && v==1000);
    CHECK(tgz_ez_money(&game,123456)==TGZ_EZ_OK);
    CHECK(r[0x497]==0x56 && r[0x498]==0x34 && r[0x499]==0x12);
    wallet_check(&game);
    CHECK(tgz_ez_money(&game,TGZ_MONEY_MAX)==TGZ_EZ_OK);
    CHECK(tgz_ez_money(&game,TGZ_MONEY_MAX+1)==TGZ_EZ_WALLET);
    CHECK(tgz_ez_balance(&game,&v)==TGZ_EZ_OK && v==TGZ_MONEY_MAX);
    r[0x499]=0xab;
    CHECK(tgz_ez_money(&game,0)==TGZ_EZ_WALLET && r[0x499]==0xab);
    r[0x499]=0x99;
    r[0x44e]=r[0x44f]=r[0x451]=0;
    r[0x97]|=0x84;
    r[0x9b]|=7;
    r[0x9c]|=0x2f;
    CHECK(tgz_ez_grow(&game)==TGZ_EZ_CARE);
    CHECK(tgz_ez_care(&game)==TGZ_EZ_OK);
    CHECK(r[0x44e]==255 && r[0x44f]==255 && r[0x451]==255);
    CHECK(r[0x450]==home->s.ram[0x450] && r[0x49a]==home->s.ram[0x49a]);
    CHECK(!memcmp(game.s.rtc,home->s.rtc,sizeof game.s.rtc));
    CHECK(!memcmp(game.s.eeprom,home->s.eeprom,sizeof game.s.eeprom));
    for (int stage=1;stage<4;stage++) {
        CHECK(r[0x457]==stage);
        TgzState before=game.s;
        CHECK(tgz_ez_grow(&game)==TGZ_EZ_OK);
        before.ram[0x97]|=1;
        CHECK(!memcmp(&before,&game.s,sizeof before));
        CHECK(tgz_ez_grow(&game)==TGZ_EZ_BUSY);
        for (int i=0;i<180 && ((r[0x97]&1) || r[0x59d] || r[0x457]==stage);i++)
            tap(0,0,100);
        tap(0,0,500);
        CHECK(r[0x457]==stage+1 && r[0x49a] && !(r[0x97]&1) && !r[0x59d]);
    }
    CHECK(tgz_ez_grow(&game)==TGZ_EZ_FINAL);
    CHECK(tgz_ez_balance(&game,&v)==TGZ_EZ_OK && v==TGZ_MONEY_MAX);
    r[0x83]=1;
    CHECK(tgz_ez_care(&game)==TGZ_EZ_ROOM);
    puts("EZ Menu passed. One request per stage 1-2-3-4, care, BCD balance and native debit.");
}

static void input_checks(const Tgz *home)
{
    game=*home;
    CHECK(!tgz_minigame(&game));
    const char path[]="aaaababbbbbb";
    for (const char *p=path;*p;p++) tap(*p=='a'?1:2,130,420);
    tap(0,0,4000);
    CHECK(tgz_minigame(&game) && game.s.ram[0x82]==0x82);
    CHECK(tgz_ez_care(&game)==TGZ_EZ_ROOM && tgz_ez_money(&game,0)==TGZ_EZ_ROOM);
    reference=game;
    for (int i=0;i<26;i++) {
        tap(4,100,0);
        CHECK(tgz_minigame(&game) && game.s.ram[0x5e1]==4);
        advance(&reference,100000,2500,0);
    }
    CHECK(memcmp(game.s.fb,reference.s.fb,sizeof game.s.fb));
    tap(0,0,140);
    CHECK(!game.s.ram[0x5e1]);
    puts("Catch Apple accepted a continuous 2600 ms C press and release.");
}

/* Compare elapsed RTC time with actual simulated wall time, including
 * the fraction of a scan that intentionally remains in the host. */
static int64_t phase_us(const Tgz *m)
{
    const TgzState *s=&m->s;
    int secs=s->rtc[0]+60*s->rtc[1]+3600*s->rtc[2];
    return secs*INT64_C(1000000)+s->ticks*TGZ_SCAN_US+
           (TGZ_TICK-s->timer+s->budget)/(TGZ_HZ/1000000);
}

static void pace_checks(const Tgz *home,const Tgz *sleeping)
{
    game=*home;
    int64_t debt=0,wall=0,active=0;
    game.s.rtc[0]=58;
    game.s.rtc[1]=59;
    game.s.rtc[2]=10;
    int64_t initial=phase_us(&game);
    unsigned max=0;
    for (int i=0;i<6500;i++) {
        int dt=i==500?250000:i==1300?89000:i==1700?340000:i==2900?111111:2000;
        wall+=dt;
        int due=(int)tgz_pace(&game,&debt,dt,false);
        CHECK(due<=TGZ_ACTIVE_LIMIT_US && due>0);
        if ((unsigned)due>max) max=due;
        advance(&game,due,2500,0);
        active+=due;
        CHECK(llabs(phase_us(&game)-initial+debt-wall)<=1);
    }
    CHECK(debt<TGZ_SCAN_US && active<wall-700000 && game.s.rtc[2]==11 && !game.s.rtc[1]);
    game=*sleeping;
    CHECK(tgz_ez_grow(&game)==TGZ_EZ_ROOM && tgz_sleep_us(&game)>2000000);
    int64_t remain=debt;
    CHECK(tgz_pace(&game,&debt,2000000,true)==2000000+remain && !debt);
    printf("Clock passed with holds up to 340 ms. Largest active interval %u us.\n",max);
}

/* Test the production time cap and PCM output together. Stall the
 * producer repeatedly during button sounds while the 8 ms codec clock
 * keeps running. No catch-up loop is allowed to recover missing lead. */
static void paced_audio_checks(const Tgz *home)
{
    int16_t block[AUDIO_CHUNK];
    for (int mode=0;mode<4;mode++) {
        game=*home;
        game.sample=tgz_sample;
        game.linear_audio=mode!=CL_AUDIO_ORIGINAL;
        s_audio_mode=mode;
        tgz_generation++;
        tgz_writer.w=tgz_head=tgz_tail=0;
        tgz_streaming=0;
        int64_t debt=0;
        int last=0;
        for (int t=1;t<=2600;t++) {
            int start=95+15*mode;
            if (t%520<start || t%520>=start+60) {
                int due=(int)tgz_pace(&game,&debt,1000*(t-last),false);
                CHECK(due<=TGZ_ACTIVE_LIMIT_US);
                last=t;
                while (due) {
                    int n=due>2500?2500:due;
                    tgz_audio_begin();
                    tgz_run(&game,n*(TGZ_HZ/1000000),t<2100 && t%520<130 ? 1 : 0);
                    tgz_audio_end((game.s.ram[0x28]&6) || game.release_cycles);
                    CHECK(!game.fault);
                    due-=n;
                }
            }
            if (!(t%8)) tgz_play(block);
        }
        CHECK(tgz_head>16000 && tgz_tail==tgz_head && !tgz_drops && !tgz_underruns);
    }
    puts("Paced playback passed with 60 ms producer stalls in all four audio profiles.");
}

static void r20_checks(const Tgz *sleeping)
{
    game=*sleeping;
    game.present=NULL;
    game.sample=NULL;
    tap(1,140,350);
    const Tgz home=game;
    tools_checks(&home);
    input_checks(&home);
    pace_checks(&home,sleeping);
    paced_audio_checks(&home);
    game=*sleeping;
}
