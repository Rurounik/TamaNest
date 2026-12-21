/* Host only. A deterministic load model, independent of wall time on the
 * Linux host. Emulated deadlines, LCD and UART all run in the real core.
 * Retain a separate verifier per guest so that interleaved calls can never
 * use the expected colour of a pixel from the other game. */
typedef struct {
    TcHleStats stats;
    uint32_t windows, digest, rtc, budget;
    int32_t debt;
} Pressure;
static Pressure pressure[2];
static bool budget_live;

static void pressure_frame(Emu *e,int x0,int y0,int x1,int y1)
{
    if (!tc_mix_ir_enabled(e)) return;
    Pressure *p=&pressure[side];
    uint32_t h=rs_fnv((const uint8_t *)e->lcd.gram,sizeof s_gram);
    p->digest=(p->digest^h)*16777619u;
    p->windows++;
    printf("FRAME %d %u %08x %d %d %d %d\n",side,p->windows,h,x0,y0,x1,y1);
}
static void pressure_prepare(void)
{
    pressure[0].budget=getenv("MIX_LOAD_A") ? (unsigned)atoi(getenv("MIX_LOAD_A")) : 0;
    pressure[1].budget=getenv("MIX_LOAD_B") ? (unsigned)atoi(getenv("MIX_LOAD_B")) : 0;
    tc_hle_mode=getenv("MIX_CHECK_PIXELS") ? 2 : 1;
    tc_lcd_done_hook=pressure_frame;
}
static void pressure_step(Unit *u,bool uart)
{
    Emu *e=&u->e;
    Pressure *p=&pressure[side];
    tc_hle=p->stats;
    unsigned budget=budget_live?p->budget:0;
#ifdef MIX_CONTROL_R23
    int max_debt=250*30000;
    (void)uart;
#else
    int max_debt=uart ? (int)(MIX_LINK_LAG_NS*30/1000):250*30000;
#endif
    p->debt+=30000;
    if (p->debt>max_debt) {
        p->rtc+=p->debt-max_debt;
        p->debt=max_debt;
    }
    unsigned work=0;
    while (p->debt>0) {
        unsigned batch=budget ? 256:20000;
        if (batch>(unsigned)p->debt) batch=(unsigned)p->debt;
        uint64_t start=e->cycles,skip=tc_prof.halt_cyc+tc_prof.idle_cyc;
        unsigned pixels=tc_hle.done;
        assert(!tc_run(e,start+batch));
        unsigned ran=(unsigned)(e->cycles-start);
        p->debt-=(int)ran;
        p->rtc+=ran;
        if (budget) {
            /* Synthetic work units. Sleeping costs much less than dispatch.
             * Charge accelerated pixel batches separately. Guest timers
             * always count the actual cycles from tc_run. */
            unsigned idle=(unsigned)(tc_prof.halt_cyc+tc_prof.idle_cyc-skip);
            unsigned busy=ran-idle;
            if (tc_hle.done!=pixels) busy=busy/28+18;
            work+=busy+idle/60;
            if (work>=budget) break;
        }
    }
    if (!budget) p->debt=0;
    while (p->rtc>=30000) {p->rtc-=30000;periph_rtc_ms(e);}
    p->stats=tc_hle;
}
static void pressure_report(bool playdate)
{
    fflush(stdout);
    for (int i=0;i<2;i++) {
        Pressure *p=&pressure[i];
        printf("LOAD %d budget=%u TX=%u RX=%u windows=%u digest=%08x\n",
               i,p->budget,units[!i].wr,units[i].rd,p->windows,p->digest);
        fflush(stdout);
        assert(units[i].active && !tc_mix_ir_enabled(&units[i].e));
#ifndef MIX_CONTROL_R23
        printf("DRAW %d direct=%u verified=%u mismatch=%u\n",i,
               p->stats.mix_direct,p->stats.match,p->stats.mismatch);
        assert(p->windows && !p->stats.mismatch);
        if (tc_hle_mode==2) assert(p->stats.match>=16384 && !p->stats.mix_direct);
        else if (playdate) assert(p->stats.mix_direct>=16384);
        else assert(p->stats.mix_direct>0);
#endif
    }
}
