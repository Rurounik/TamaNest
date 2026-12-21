/* Linux only. Reuse the production worker and the benchmark's virtual clock.
 * Run in a private temporary directory with a freshly generated test save. */
#define WG_STAGE_SAVE
#define main preparation_main
#include "onmeets_local.c"
#undef main

extern unsigned long long day_thumb;
static unsigned long long labels, polls, ticks;
#ifdef T18_VERIFY_LABEL
/* Replay each native label pixel in the original guest code. r12 is scratch
 * and the guarded caller replaces arithmetic flags before reading them. */
void t18_verify_label(arm7_t *cpu, uint32_t value, uint32_t charge)
{
    (void)charge; /* timing is deliberately shorter with Fast Menus */
    arm7_t ref=*cpu;
    uint8_t stack[256];
    uint32_t sp=ref.r[13]-0xf8000000u;
    assert(sp<=T18_SRAM_SIZE && sp>=sizeof stack);
    memcpy(stack,t18_sram+sp-sizeof stack,sizeof stack);
    ref.cycles=0; ref.cyc_mult=1;
    while (ref.r[15]!=(cpu->r[14]&~1u) || ref.r[13]!=cpu->r[13]) {
        assert(ref.cycles<100000);
        arm7_step(&ref);
    }
    memcpy(t18_sram+sp-sizeof stack,stack,sizeof stack);
    assert(ref.r[0]==value && ref.r[1]==cpu->r[14]);
    assert(ref.r[2]==cpu->r[8] && ref.r[3]==cpu->r[9]);
    for (int i=4;i<=11;i++) assert(ref.r[i]==cpu->r[i]);
    labels++;
}
#endif
#ifdef T18_VERIFY_POLL
/* Check the interrupted polling path against the guest instruction by
 * instruction, including exact flags, registers, writes and cycle count. */
void t18_verify_poll(arm7_t *cpu, uint32_t pc, uint32_t nzcv, const uint32_t *r,
                     uint32_t cpsr, uint32_t cycles, const uint32_t *addr,
                     const uint8_t *data, int n)
{
    arm7_t ref=*cpu;
    ref.r[15]=pc; ref.cpsr=(ref.cpsr&0x0fffffffu)|(nzcv<<28);
    ref.cycles=0; ref.cyc_mult=1;
    uint8_t orig[1024];
    assert(n>=0 && n<=(int)sizeof orig);
    for(int i=0;i<n;i++) orig[i]=t18_sram[addr[i]];
    while(ref.cycles<cycles) arm7_step(&ref);
    assert(ref.cycles==cycles && ref.cpsr==cpsr && !memcmp(ref.r,r,sizeof ref.r));
    for(int i=0;i<n;i++) {
        assert(t18_sram[addr[i]]==data[i]);
        t18_sram[addr[i]]=orig[i];
    }
    polls++; ticks+=cycles;
}
#endif

static void segment(const char *name,int keymask,int ms,FILE *views)
{
    const unsigned before=draws;
    const unsigned long long start=day_thumb;
    int first=-1, last=-1;
    for(int i=0;i<ms;i+=2) {
        unsigned prev=draws;
        step(i<86?keymask:0,2000);
        s_tone_tail=s_tone_head;
        if(draws!=prev) {
            if(first<0) first=i+2;
            last=i+2;
        }
    }
    if(views) assert(fwrite(s_ready,1,sizeof s_ready,views)==sizeof s_ready);
    printf("%s %u %d %d %llu\n",name,draws-before,first,last,day_thumb-start);
}

/* Only in the yard benchmark. Capture the first completed destination
 * after the new chime starts. An older animation may finish during input. */
static void page_press(int interval, FILE *views)
{
    const unsigned long long work=day_thumb;
    const unsigned notes[]={660,0,1047,0,1319,0,1568,0};
    unsigned n=0,first=0,extra=0,selected=0,dest=0;
    static uint16_t start[128*128];
    memcpy(start,s_ready,sizeof start);
    unsigned from=t18_sram[0xd804];
    unsigned long long at_dest=0;
    uint64_t previous=0;
    for(int i=0;i<interval;i+=2){
        unsigned before=draws;
        step(i<86?2:0,2000);
        if(!selected && t18_sram[0xd804]!=from) selected=i+2;
        if(!dest && draws!=before) {
            unsigned changed=0;
            for(unsigned k=0;k<128*128;k++) changed+=s_ready[k]!=start[k];
            if (changed>128*128/2) {
                dest=i+2; at_dest=day_thumb-work;
            } else extra++;
        }
        if(i==198 && interval==1800) printf("first200 %llu\n",day_thumb-work);
        while(s_tone_tail!=s_tone_head){
            ToneEvt ev=s_tone_q[s_tone_tail++&(TONE_Q-1)];
            if(n>=8 || (!n && !ev.hz && interval==180)) continue;
            assert(ev.hz==notes[n]);
            if(n) {
                int64_t delta=(int64_t)(ev.ns-previous)-(n%2 ? 30000000:10000000);
                /* The attack keeps its first timestamp, the release is direct.
                 * At a 2 ms step this adds a slice to an observed note and
                 * subtracts one from its rest, with one slice of jitter. */
                assert(llabs(delta-(n%2 ? 2000000 : -2000000))<=2000000);
            }
            n++; previous=ev.ns;
        }
        if(!first && n && draws!=before){
#ifdef T18_WG_VERIFY
            if (s_fast_menus) assert(t18g_wg_presented());
#endif
            first=i+2;
            assert(fwrite(s_ready,1,sizeof s_ready,views)==sizeof s_ready);
        }
    }
    assert(first && (n==8 || (interval==180 && n>=7)));
    printf("event %u %u %u %llu %llu\n",selected,dest,extra,at_dest,day_thumb-work);
    printf("page %u %llu\n",first,day_thumb-work);
}

int main(int argc,char **argv)
{
    static uint8_t rom[TG18_FLASH_SIZE];
    const uint8_t *blk[128];
    assert(argc==4);
    if(!strcmp(argv[2],"seed")){
        char *args[]={argv[0],argv[1],"fast",NULL};
        return preparation_main(3,args);
    }
    const int pages=!strncmp(argv[2],"pages",5);
    FILE *f=fopen(argv[1],"rb");
    assert(f && fread(rom,1,sizeof rom,f)==sizeof rom);
    fclose(f);
    for (int i=0;i<128;i++) blk[i]=rom+65536*i;
    assert(t18g_open(blk,NULL) && t18g_load(pages ? "child.sav" : "check.sav"));
    t18g_set_cpu_k(4); t18g_set_native_rate(40); t18g_set_draw_mode(2);
    t18_hle_q=t18_fp_q=16; s_fast_menus=true;
    if(pages) s_fast_menus=atoi(argv[2]+5)!=0;
    segment("load",0,500,NULL);
    t18g_set_time(2026,12,20,12,0,0);
    segment("clock",0,1500,NULL);
    if(pages) {
        segment("settle",0,6000,NULL);
        assert(t18g_ram_rd(t18g_home_byte())==1 && eg_read(0x52,1)==2);
        FILE *views=fopen(argv[3],"wb");
        assert(views);
        const int gap=atoi(argv[2]+5);
        for(int i=0;i<((gap && gap<1800)?12:3);i++) page_press(gap?gap:1800,views);
        assert(!fclose(views));
#ifdef T18_WG_VERIFY
        extern uint64_t wg_test_pixels, wg_test_special, wg_test_windows, wg_test_colours;
        assert(t18g_wonder() && wg_test_pixels && wg_test_windows && wg_test_colours);
        printf("WG %llu %llu %llu %llu\n", (unsigned long long)wg_test_pixels,
            (unsigned long long)wg_test_special,(unsigned long long)wg_test_windows,(unsigned long long)wg_test_colours);
#endif
        printf("checks %llu %llu\n",polls,ticks);
        t18g_close();
        return 0;
    }
    const int interval=atoi(argv[2]);
    segment("back",2,interval ? interval : 600,NULL);
    segment("room",0,6000,NULL);
    assert(t18g_ram_rd(t18g_home_byte())==1);
    if(interval) {
        assert(interval>=160 && interval<=320);
        FILE *views=fopen(argv[3],"wb");
        assert(views);
        for(int i=0;i<12;i++) segment("icon",1,interval,views);
        assert(!fclose(views));
    } else if(!strcmp(argv[2],"room")) {
        segment("steady",0,18000,NULL);
    } else {
        FILE *views=fopen(argv[3],"wb");
        assert(views);
        for(int i=0;i<12;i++) segment("icon",1,600,views);
        for(int i=0;i<3;i++) {
            segment("wait",0,1500,NULL);
            segment("meal",2,600,views);
        }
        segment("eating",0,6000,NULL);
        segment("return",0,12000,NULL);
        assert(!fclose(views));
        assert(t18g_ram_rd(t18g_home_byte())==1);
#ifdef T18_VERIFY_LABEL
        assert(labels>0 && polls>0);
        extern uint32_t t18_lf_gb,t18_lf_c4;
        assert(t18_lf_gb && t18_lf_c4);
#endif
    }
    printf("checks %llu %llu %llu\n",labels,polls,ticks);
    t18g_close();
    return 0;
}
