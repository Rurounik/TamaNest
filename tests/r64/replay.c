// SPDX-License-Identifier: GPL-3.0-or-later
/* Host test for the ON/Meets firmware adapter. All input files read-only. */
#include "t18cpu.h"
#include "t18_game.h"
#include "r64.h"
#include <string.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <inttypes.h>
void t18rec_ble(int type,const uint8_t *p,int n){}
void tg18_link_out(const uint8_t *d,int n){}
void tg18_link_ir_arm(void){}
void tg18_link_ir_out(uint8_t b){}
int tg18_link_ir_in(uint8_t *b){return 0;}
int tg18_link_ir_avail(void){return 0;}
int tg18_link_ir_fast(void){return 0;}
unsigned tg18_link_ir_tx_room(void){return 0;}
unsigned tg18_link_ir_in_many(uint8_t *d,unsigned n){return 0;}
static uint8_t cart[8388608];
static const uint8_t *bank[128];
extern uint32_t t18_fp_q,t18_fp_calls;
static unsigned fold(unsigned h,const void *p,unsigned n){
    const uint8_t *a=p;
    while(n--)h=(h^*a++)*16777619u;
    return h;
}
/* The ROM may start its next draw between a scan and take_view().
 * Check the job on the scan itself, then compare the exact bytes. */
static uint8_t expected[32768];
static bool delivered,complete;
void r64_check_source(const uint8_t *frame){
    assert(!t18_r64.invalid && !t18_r64.job && t18_r64.pending);
    assert(frame==t18_sram+(t18_r64.source-0xf8000000u));
    memcpy(expected,frame,sizeof expected);
    delivered=true;
    complete=t18_r64.full;
}
static unsigned env_ms(const char *name,unsigned dflt){
    return getenv(name)?(unsigned)strtoul(getenv(name),NULL,10):dflt;
}
static void start(const char *path){
    assert(t18g_open(bank,NULL));
    if(strcmp(path,"-"))assert(t18g_load(path));
    t18g_set_draw_mode((int)env_ms("DRAW_MODE",2));
    t18g_set_native_rate(env_ms("RATE",40));
}
static void checkpoint(const char *path){
    assert(!t18g_cow_fails());
    assert(t18g_snapshot() && t18g_write_snapshot(path));
}
int main(int ac,char **av){
    if(ac!=6){
        fprintf(stderr,"Usage: replay ROM SAVE_OR_DASH NEW_SAVE MS KEYS\n");
        return 2;
    }
    if(!access(av[3],F_OK)){fprintf(stderr,"Output must be a new file\n");return 2;}
    FILE *f=fopen(av[1],"rb");
    assert(f && fread(cart,1,sizeof cart,f)==sizeof cart && fgetc(f)==EOF);
    fclose(f);
    unsigned initial=fold(1,cart,sizeof cart);
    for(int i=0;i<128;i++)bank[i]=cart+(i<<16);
    start(av[2]);
    unsigned end=(unsigned)atoi(av[4]), step=env_ms("STEP_MS",1);
    unsigned first=env_ms("FIRST_MS",2000),gap=env_ms("GAP_MS",800),held=env_ms("HELD_MS",120);
    unsigned reset=env_ms("RESET_MS",UINT32_MAX),sv=t18_fp_calls,last=0;
    unsigned split=0,pics=0,tones=0,video=1,tone=1,sequence=1,prev=0,note=0;
    unsigned first_write=UINT32_MAX,last_write=0,writes=0,wakes=0;
    int awake=0;
    bool link=getenv("LINK_BUSY")!=NULL;
    assert(step>0 && step<=2 && end%step==0 && held<=gap && gap);
    for(unsigned ms=0;ms<end;ms+=step){
        if(ms==reset){t18g_reset();awake=0;}
        unsigned i=ms>=first?(ms-first)/gap:UINT32_MAX;
        int key=i<strlen(av[5]) && (ms-first)%gap<held?av[5][i]-'0':0;
        assert(key>=0 && key<=7);
        t18g_radio_busy(link);
        delivered=false;
        t18g_run_us(step*1000,key);
        if(!t18g_screen_on())awake=0;
        unsigned count=t18_fp_calls-sv;
        if(count){
            if(first_write==UINT32_MAX)first_write=ms;
            last_write=ms+step;writes+=count;
        }
        if(!link && count>=4){last=ms;t18_fp_q=4;}
        if(link || ms-last>150)t18_fp_q=16;
        sv=t18_fp_calls;
        uint32_t hz=t18g_tone_hz();
        tone=fold(tone,&hz,4);
        if(hz!=note){
            if(getenv("TONES"))fprintf(stderr,"tone %u %u\n",ms,hz);
            note=hz;tones++;
        }
        bool repeat=false;
        const uint16_t *p=t18g_take_view(&repeat);
        assert((p!=NULL)==delivered);
        if(p){
            assert(!repeat && !memcmp(p,expected,sizeof expected));
            unsigned v=fold(1,p,32768);
            video=fold(fold(video,&ms,4),p,32768);
            if(!pics || prev!=v)sequence=fold(sequence,p,32768);
            prev=v;pics++;
            if(!awake){
                if(getenv("CHECK_BOOT") && (ms>=reset || !strcmp(av[2],"-")))assert(complete);
                awake=1;wakes++;
                fprintf(stderr,"first %u full %d hash %08x\n",ms,complete,v);
            }
            if(getenv("FRAME_TIMES"))fprintf(stderr,"frame %u %08x\n",ms,v);
        }
        unsigned job=t18_r64.job;
        if(getenv("SPLIT") && job && !(split&(1u<<job))){
            checkpoint(av[3]);t18g_close();start(av[3]);
            split|=1u<<job;
        }
    }
    assert(fold(1,cart,sizeof cart)==initial && pics && !t18g_cow_fails());
    assert(!link || !t18_r64.words);
    if(getenv("CHECK_BOOT"))assert(wakes>=2);
    printf("frames=%u unique=%08x video=%08x tones=%u sound=%08x writes=%u start=%u end=%u span=%u groups=%u words=%u wakes=%u split=%u\n",
           pics,sequence,video,tones,tone,writes,writes?first_write:0,last_write,
           writes?last_write-first_write:0,t18_r64.batches,t18_r64.words,wakes,split);
    checkpoint(av[3]);t18g_close();
    return 0;
}
