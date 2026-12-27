/* Deterministic, ROM-free differential test for the TG18 compositor.
 * Compile once with the regular sampler and once with the indexed spans. */
#include <assert.h>
#include <stdlib.h>
#include <stdio.h>
#include "t18cpu.c"
static uint8_t ram[T18_SRAM_SIZE], flash[131072];
static uint32_t seed=731, hash=0, slices=0, pixels=0;
static uint32_t rnd(void) { seed=1664525u*seed+1013904223u; return seed>>8; }
static void put16(uint8_t *p,uint16_t v) {p[0]=v;p[1]=v>>8;}
static void put32(uint8_t *p,uint32_t v) {put16(p,v);put16(p+2,v>>16);}
static void add(uint32_t value) {hash=(hash^value)*16777619u;}
static void scene(int id,int kind,int en,int compact) {
    static const unsigned flags[]={0,0x10,0x20,0x30,0x40,0x8000,0x8010,0x400,0xc00,
                                   0x1000,0x2000,0x4000,0x8040,0x4010,0,0};
    const unsigned n=id%17==0?26u:1u+rnd()%9;
    const uint32_t start=0xf8000000u, fb=start+65536;
    memset(ram,0,sizeof ram); memset(&hv,0,sizeof hv);
    t18_sram=ram; t18_hle_pc=start+256;
    put32(ram+256,0x465fb5f0u); put32(ram+268,0x9203b08bu);
    hv.fbv=start+512; put32(ram+512,fb);
    hv.kind=kind; hv.en=en; hv.compact=compact;
    for(int k=0;k<K_N;k++)
        hct_en[k]=HCT[kind-1][k]+(k==K_SH||k==K_NOHIT?HF_EN_SH:k==K_FBP?HF_EN_FB:0);
    hv.tr=start+1024; hv.lo=start+768;
    if(id%7==0) {ram[768]=3;ram[769]=76;}
    for(int i=0;i<1536;i++) ram[1024+i]=rnd();
    hv.L=start+4096; hv.cnt=kind==1?8:4; hv.rec=hv.cnt+4;
    ram[4096+hv.cnt]=n;
    for(int i=0;i<16384;i++) put16(ram+65536+i*2,(i&1)?rnd()&511:0x1234);
    for(unsigned j=0;j<n;j++) {
        uint8_t *e=ram+4096+hv.rec+MIX_LAYER_BYTES*j;
        unsigned pos=(id%19==0 && j==0)?65524:2016*j;
        unsigned mode=j?flags[(id+j)%16]:0;
        flash[pos]=128; flash[pos+2]=7;
        put32(e,0x20000000u+pos);
        put16(e+4,!j?0:n>24?0:(int)(rnd()%180)-48);
        put16(e+6,!j||n>24?0:rnd()%14);
        e[8]=(!j||n>24)?128:1+rnd()%118; e[9]=128;
        put16(e+12,j?rnd()%178:(id%13==0?495:0)); put16(e+14,mode);
    }
    arm7_t cpu={.cyc_mult=1+rnd()%6,.cycles=0x100000007ull};
    cpu.r[14]=0xf8000501u; cpu.r[0]=0; cpu.r[1]=10; cpu.r[2]=rnd()%9; cpu.r[3]=127-rnd()%14;
    t18_hle_q=(uint32_t[]){1,8,16}[id%3];
    pixels+=(cpu.r[3]-cpu.r[2]+1)*11;
    unsigned calls=0;
    do {
        uint64_t target=cpu.cycles+(id%9==0?1:1+rnd()%195000);
        int taken=t18_hle_fill(&cpu,target);
        assert(taken && ++calls<2000);
        ++slices;
        add(cpu.cycles);add(cpu.cycles>>32);add(hv.x);add(hv.y);add(hv.idx);add(hv.on);
        if(hv.on) { /* force a new palette and visibility at resumptions */
            ram[1025]^=67;
            if(n>1)ram[4096+hv.rec+MIX_LAYER_BYTES+4]^=1;
        }
    } while (hv.on);
    assert(cpu.r[15]==0xf8000500u);
    for (int i=65536;i<98304;i+=2) add(g16(ram+i));
}
int main(void) {
    t18_fblk[0]=flash; t18_fblk[1]=flash+65536;
    for(size_t i=0;i<sizeof flash;i++)flash[i]=rnd();
    for(int k=1;k<=2;k++)for(int en=0;en<=1;en++)
        for(int i=0;i<100;i++)scene(i,k,en,0);
    for(int i=0;i<100;i++)scene(i,2,0,1);
#ifdef T18_WG_VERIFY
    assert(wg_test_pixels>10000 && wg_test_colours>10000);
#endif
    printf("500 scenes, %u slices, %u pixels, digest %08x\n",slices,pixels,hash);
}
