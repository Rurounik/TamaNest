/* Host replay of user-supplied 8 MiB images, with no writes to disk. */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <assert.h>
#include <time.h>
#include "t18_game.h"
#include "t18cpu.c"
static uint8_t rom[8388608];
static const uint8_t *blk[128];
static uint64_t pixels,frames,events;
static uint32_t image=1, timing=1;
static void (*done)(void);
static uint32_t digest(uint32_t h,const void *p,size_t n) {
    const uint8_t *b=p;
    for (size_t i=0;i<n;i++) h=(h^b[i])*16777619u;
    return h;
}
#ifdef PROFILE_RASTER
#include "measure.h"
#endif
static void window(void) {
#ifdef PROFILE_RASTER
    sample();
#endif
    if (hv.a3>=hv.a2 && hv.a1>=hv.a0) pixels+=(hv.a3-hv.a2+1)*(hv.a1-hv.a0+1);
    uint32_t addr=g32(sp_(hv.fbv))-0xf8000000u;
    if (addr<=T18_SRAM_SIZE-32768) image=digest(image,t18_sram+addr,32768);
    uint64_t now=t18g_cycles();
    timing=digest(timing,&now,sizeof now);
    done();
}
int main(int argc,char **argv) {
    if(argc<2) return 2;
    FILE *f=fopen(argv[1],"rb");
    if(!f || fread(rom,1,sizeof rom,f)!=sizeof rom || fgetc(f)!=EOF) return 2;
    fclose(f);
    for(int i=0;i<128;i++) blk[i]=rom+(i<<16);
    if(!t18g_open(blk,NULL)) return 3;
    done=t18_hle_done_fn;
    t18_hle_done_fn=window;
    t18g_set_draw_mode(argc>4?atoi(argv[4]):2);
    t18g_set_native_rate(40);
#ifdef PROFILE_RASTER
    trials=argc>5?atoi(argv[5]):20;
    interval=argc>6?atoi(argv[6]):192000;
    if(!interval) return 2;
#endif
    int ms=argc>2?atoi(argv[2]):30000;
    int q=argc>3?atoi(argv[3]):16;
    unsigned prior=0; uint32_t prev=0;
    for(int i=0;i<ms;i+=2) {
        static const int keys[]={2,2,1,2,1,2,2,2,4,1,2,4};
        int key=i>=2200 && i%700<100?keys[(i/700)%12]:0;
        t18_hle_q=q;
        t18g_wg_input(q==1,prior,key);
        prior=key;
        t18g_run_us(2000,key);
        uint32_t tone=t18g_tone_hz();
        timing=digest(timing,&tone,4);
        bool repeat;
        const uint16_t *pic=t18g_take_view(&repeat);
        if(pic) {
            events++;
            uint32_t v=digest(1,pic,32768);
            frames+=prev!=v;
            prev=v;
        }
    }
    printf("kind=%u en=%u wg=%d fills=%u pixels=%llu hash=%08x timing=%08x cycles=%llu ram=%08x frames=%llu views=%llu\n",hv.kind,hv.en,t18_wg_cart,t18_hle_n,(unsigned long long)pixels,image,timing,(unsigned long long)t18g_cycles(),digest(1,t18_sram,T18_SRAM_SIZE),(unsigned long long)frames,(unsigned long long)events);
#ifdef PROFILE_RASTER
    report();
#endif
#ifdef T18_WG_VERIFY
    printf("fast=%llu colours=%llu labels=%llu\n", (unsigned long long)wg_test_pixels, (unsigned long long)wg_test_colours, (unsigned long long)wg_test_labels);
#endif
    t18g_close();
    return t18_hle_n?0:4;
}
/* No external peer in a graphics replay. */
void tg18_link_out(const uint8_t *d,int n) {}
void tg18_link_ir_arm(void) {}
void tg18_link_ir_out(uint8_t b) {}
int tg18_link_ir_in(uint8_t *b) {return 0;}
int tg18_link_ir_avail(void) {return 0;}
int tg18_link_ir_fast(void) {return 0;}
unsigned tg18_link_ir_tx_room(void) {return 0;}
unsigned tg18_link_ir_in_many(uint8_t *d,unsigned n) {return 0;}
