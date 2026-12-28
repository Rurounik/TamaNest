// SPDX-License-Identifier: GPL-3.0-or-later
/* The normal and optimized interpreters share a clock. Compare against
 * elapsed time and the cartridge's own counters, not just each other. */
static void rtc_edges(const Tgz *sleeping)
{
    static const uint8_t before[][4]={
        /* hour, minute, second, expected $2e bits one second later */
        {8,12,15,0}, {8,12,59,1}, {8,59,59,3}, {23,59,59,7}
    };
    for (unsigned i=0;i<sizeof before/sizeof before[0];i++) {
        game=*sleeping;
        TgzState *s=&game.s;
        s->ram[0x3f]=0; /* Hold off the ISR to inspect the latch. */
        s->ticks=0;
        s->timer=TGZ_TICK;
        s->budget=0;
        s->rtc[2]=before[i][0];
        s->rtc[1]=before[i][1];
        s->rtc[0]=before[i][2];
        int t=(s->rtc[2]*3600+s->rtc[1]*60+s->rtc[0]+1)%86400;
        advance(&game,999999,2500,0);
        CHECK(!s->pending);
        advance(&game,1,1,0);
        CHECK(s->pending==before[i][3]);
        CHECK(s->rtc[2]==t/3600 && s->rtc[1]==t/60%60 && s->rtc[0]==t%60);
    }
    puts("RTC latch passed at a second, minute, hour and midnight.");
}

/* A timer IRQ starts the hourly checkpoint in the dark. Include taps
 * shorter than the checkpoint itself and presses straddling midnight. */
static void rollover_wakes(const Tgz *sleeping)
{
    static const int offsets_ms[]={-5,0,1,12,25,35,50};
    for (int k=1;k<=4;k*=2) for (unsigned j=0;j<sizeof offsets_ms/sizeof offsets_ms[0];j++) {
        game=*sleeping;
        TgzState *s=&game.s;
        uint8_t *r=s->ram;
        s->rtc[2]=r[0x458]=23;
        s->rtc[1]=r[0x459]=59;
        s->rtc[0]=59;
        r[0x98]|=32;
        s->ticks=0;
        s->timer=TGZ_TICK;
        s->budget=0;
        unsigned shown=windows;
        advance(&game,1000000+1000*offsets_ms[j],2500,0);
        CHECK(!s->lit && windows==shown);
        tap(k,5,450);
        CHECK(s->lit && !s->wait && !s->press && windows>shown);
        CHECK(!s->rtc[0] && !s->rtc[1] && !s->rtc[2]);
        CHECK(r[0x44a]==sleeping->s.ram[0x44a]+1);
        CHECK(r[0x5f7]==sleeping->s.ram[0x5f7]+1);
        CHECK(r[0x4f8]==sleeping->s.ram[0x4f8]+1);
    }
    puts("A, B and C passed 21 midnight wake races with single date and care updates.");
}

static void care_checks(const Tgz *sleeping)
{
    rtc_edges(sleeping);
    rollover_wakes(sleeping);
    game=*sleeping;
    tap(1,140,350);
    const Tgz home=game;
    const uint8_t *r=game.s.ram;
    CHECK(game.s.lit && !game.s.wait && r[0x457]==1);
    CHECK(r[0x44e]==155 && r[0x44f]==155 && r[0x451]==155);
    CHECK(r[0x4f7]==1 && r[0x4f8]==1 && r[0x49a]==192);
    /* The starting clock is 08:01:36. The room must stay visible
     * across one minute boundary and go dark after 60 idle seconds. */
    advance(&game,58500000,2500,0);
    CHECK(game.s.lit && r[0x4f7]==2 && r[0x4f8]==2 && r[0x49a]==192);
    CHECK(r[0x44e]==155 && r[0x44f]==155 && r[0x451]==155);
    CHECK(r[0x4ba]==8 && !(r[0x97]&4));
    advance(&game,1500000,2500,0);
    CHECK(!game.s.lit && tgz_sleep_us(&game)>0);
    /* Count the first alert with full meters. Seed the RTC just
     * before each real boundary, then execute the interrupt, room and
     * care handlers. Never inject care or write a guest timer. */
    game=home;
    CHECK(tgz_ez_care(&game)==TGZ_EZ_OK);
    for (int i=1;i<=39;i++) {
        game.s.rtc[0]=59;
        game.s.ticks=48;
        advance(&game,500000,2500,0);
        CHECK(game.s.lit && r[0x4f8]==1+i && r[0x49a]==192);
        int tens=(1+i)/10;
        CHECK(r[0x44e]==255-4*tens && r[0x44f]==255-4*tens && r[0x451]==255-6*tens);
        CHECK(!!(r[0x97]&4)==(i>=36 && i<39));
        CHECK(!!(r[0x9a]&128)==(i==39));
        if (i<=36) CHECK(r[0x4ba]==7*i);
    }
    /* During WAI a timer wake must not flash a frame. Verify catch-up
     * on manual wake both before and after an hourly background save. */
    static const int minutes[]={1,9,10,30,59,60,61};
    for (unsigned i=0;i<sizeof minutes/sizeof minutes[0];i++) {
        game=*sleeping;
        int n=minutes[i];
        unsigned shown=windows;
        advance(&game,n*INT64_C(60000000),1000000,0);
        CHECK(windows==shown && !game.s.lit && game.s.wait);
        tap(2,140,350);
        CHECK(game.s.lit && windows>shown && r[0x4f8]==(1+n)%60);
        CHECK(r[0x49a]==192-(1+n)/60 && r[0x4f7]==(1+n)%10);
        CHECK(r[0x44e]==155-4*((1+n)/10) && r[0x44f]==r[0x44e]);
        CHECK(r[0x451]==155-6*((1+n)/10) && r[0x4ba]==4*(1+n));
    }
    /* Night in the bedroom. The cartridge reduces hunger by one
     * and skips the usual health and mood costs. */
    game=*sleeping;
    game.s.rtc[2]=game.s.ram[0x458]=23;
    game.s.ram[0x98]|=32;
    advance(&game,600000000,1000000,0);
    CHECK(!game.s.lit && game.s.wait);
    tap(1,140,350);
    CHECK(r[0x44e]==154 && r[0x44f]==155 && r[0x451]==155);
    puts("Care, 36/39 minute alert/soiling, 60 s LCD timeout and seven wake intervals passed.");
    game=*sleeping;
}
