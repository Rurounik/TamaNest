/* Optional host-only microbenchmark. Replay each completed rectangle
 * from a private copy of its end state. Restore the guest after every
 * trial and exclude all copies, hashing and LCD work from the timer. */
static uint64_t ns_total, texels;
static unsigned trials, interval;
static uint64_t clock_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC,&ts);
    return ts.tv_sec*1000000000ull+ts.tv_nsec;
}
static void sample(void) {
    if (!trials || hv.a3>=128 || hv.a1>=128 || hv.a3<hv.a2 || hv.a1<hv.a0) return;
    static uint8_t snap[T18_SRAM_SIZE];
    memcpy(snap,t18_sram,sizeof snap);
    __typeof__(hv) keep=hv;
    uint32_t saved=t18_hle_done, count=t18_hle_n;
#ifdef BASE_R58
    uint32_t windows=t18_wg_windows, area=t18_wg_area;
#else
    uint32_t area=t18_fill_area;
#endif
    void (*next)(void)=t18_hle_done_fn;
    t18_hle_done_fn=NULL;
    arm7_t base={.cyc_mult=4};
    base.r[0]=hv.a0; base.r[1]=hv.a1; base.r[2]=hv.a2; base.r[3]=hv.a3;
    base.r[14]=hv.lr; base.r[13]=hv.sp;
    for(unsigned repeat=0;repeat<=trials;repeat++) {
        arm7_t c=base;
        uint64_t deadline=interval;
        uint64_t start=clock_ns();
        do {
            int ok=t18_hle_fill(&c,deadline);
            assert(ok);
            deadline+=interval;
        } while(hv.on);
        uint64_t elapsed=clock_ns()-start;
        if (repeat) ns_total+=elapsed;
        hv=keep;
        memcpy(t18_sram,snap,sizeof snap);
    }
    texels+=(uint64_t)(hv.a1-hv.a0+1)*(hv.a3-hv.a2+1)*trials;
    t18_hle_done=saved; t18_hle_n=count;
#ifdef BASE_R58
    t18_wg_windows=windows; t18_wg_area=area;
#else
    t18_fill_area=area;
#endif
    t18_hle_done_fn=next;
}
static void report(void) {
    if (texels) printf("bench ns=%llu pixels=%llu ns/px=%.3f\n",
        (unsigned long long)ns_total,(unsigned long long)texels,(double)ns_total/texels);
}
