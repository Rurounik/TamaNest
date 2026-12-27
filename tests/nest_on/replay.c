// SPDX-License-Identifier: GPL-3.0-or-later
/* Host-only checks. Cartridge bytes and game states stay outside the repository. */
#include "nest.h"
#include "t18_game.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

static u8 cart[8388608];
static u64 buffer[7100];
static unsigned tx_count;
static u8 last_tx;
static u8 peer[32];
static int queued;
int tg18_link_ir_avail(void){return queued;}
int tg18_link_ir_in(u8 *x){if(!queued)return 0;*x=peer[--queued];return 1;}
void tg18_link_ir_arm(void){}
int tg18_link_ir_fast(void){return 0;}
void tg18_link_ir_out(u8 x){tx_count++;last_tx=x;}
void tg18_link_out(const u8 *p,int n){(void)p;(void)n;}
unsigned tg18_link_ir_tx_room(void){return 128;}
void t18rec_ble(int type,const u8 *p,int n){(void)type;(void)p;(void)n;}
static u32 fold(u32 h,const void *data,size_t n){
    const u8 *p=data;
    while(n--)h=(h^*p++)*16777619u;
    return h;
}
static void start(void){
    const u8 *banks[128];
    for(int i=0;i<128;i++)banks[i]=cart+i*65536;
    assert(t18g_open(banks,NULL));
    nest_cache_bind(buffer,sizeof buffer);
}
static void test_core(void){
    memset(cart,255,sizeof cart);
    start();
    tg18_t *m=nest_live;
    u32 *r=m->cpu.r;
    /* MOV r0,#1 / ADDS r1,r0,#2 / BX r2. */
    u32 a[]={0xe3a00001,0xe2901002,0xe12fff12};
    memcpy(t18_sram,a,sizeof a);r[15]=NR;r[2]=NR+33;
    for(int i=0;i<3;i++)nest_instruction(m);
    assert(r[0]==1 && r[1]==3 && (m->cpu.cpsr&32) && r[15]==NR+32);
    u16 thumb[]={0x2007,0x3009,0x3804,0x6008,0x680b,0x2b0c,0xd100,0x4770};
    memcpy(t18_sram+32,thumb,sizeof thumb);
    r[1]=NR+512;r[14]=CART+128;
    for(int i=0;i<8;i++)nest_instruction(m);
    assert(r[3]==12 && r[15]==CART+128 && !(m->cpu.cpsr&32));
    assert(t18_sram_rd(512,4)==12 && !m->code_faults);
    for(unsigned key=0;key<8;key++){
        tg18_run_us(m,0,key);
        assert((nest_read(m,0xc0000020,4)>>5&7)==key);
    }
    /* Native timer, UART, RX FIFO and cartridge copy-on-write. */
    nest_write(m,0xc0020088,65536-3000,4);
    nest_write(m,0xc0020084,32768,4);
    nest_write(m,0xc0020080,8192,4);
    assert(tg18_tone_hz(m)==2000);
    nest_write(m,0xc0020080,0,4);
    assert(!tg18_tone_hz(m));
    nest_write(m,0xc0060008,8192,4);
    nest_write(m,0xc0060000,0x42,1);
    assert(tx_count==1 && last_tx==0x42);
    peer[0]=0x7b;queued=1;
    assert(nest_read(m,0xc0060000,1)==0x7b && !queued);
    t18_flash_prog(65535,0x5a);t18_flash_prog(65535,0x0f);
    assert(t18_flash_rd(65535)==10 && cart[65535]==255);
    t18_flash_erase(65535,2);
    assert(t18_flash_rd(65535)==255 && t18_flash_rd(65536)==255);
    /* A bulk NOR write that crosses a bank boundary keeps the cartridge
     * immutable. A second write may clear more bits, never restore them. */
    for(unsigned i=0;i<128;i++)t18_sram[2000+i]=0x7e;
    assert(nest_program(CART+65500,NR+2000,128));
    memset(t18_sram+2000,0x3f,128);
    assert(nest_program(CART+65500,NR+2000,128));
    for(unsigned i=65500;i<65628;i++)assert(t18_flash_rd(i)==0x3e&&cart[i]==255);
    assert(!nest_program(CART,CART+4,16));
    assert(!nest_program(CART+8388604,NR+2000,128));
    assert(!nest_program(CART+500,NR+131071,2));
    /* Stable terminal register state after a copy cut by a host deadline. */
    t18g_reset();
    u32 code[]={0xe5f13001,0xe4c03001,0xe1500002,0x1afffffb,0xeafffffe};
    memcpy(t18_sram,code,sizeof code);r[15]=NR;r[0]=NR+512;r[1]=NR+127;r[2]=r[0]+97;
    for(unsigned i=0;i<97;i++)t18_sram[128+i]=i+3;
    for(unsigned i=0;i<20;i++)tg18_run_us(m,5,0);
    assert(!memcmp(t18_sram+128,t18_sram+512,97));
    assert(r[0]==r[2] && r[1]==NR+224 && r[3]==99 && (m->cpu.cpsr>>28)==6);
    assert(m->cpu.cycles>=9600 && m->cpu.cycles<9624);
    u8 disk[2988];
    assert(tg18_save_state(m,disk,sizeof disk)==sizeof disk);
    assert(tg18_load_state(m,disk,sizeof disk-1)<0);
    assert(!tg18_load_state(m,disk,sizeof disk));
    assert(!m->code_faults);
    t18g_close();
    puts("ARM / Thumb, buttons, timer, serial, flash, copy and state checks passed");
}
int main(int argc,char **argv){
    if(argc==1){test_core();return 0;}
    if(argc!=6){
        fprintf(stderr,"usage: replay ROM SAVE_IN_OR_DASH SAVE_OUT MILLISECONDS KEYS\n");
        return 2;
    }
    FILE *in=fopen(argv[1],"rb");
    assert(in && fread(cart,1,sizeof cart,in)==sizeof cart && fgetc(in)==EOF);
    fclose(in);
    u32 before=fold(1,cart,sizeof cart);
    start();
    if(strcmp(argv[2],"-"))assert(t18g_load(argv[2]));
    tg18_t *m=nest_live;
    u64 goal=m->goal;
    unsigned frames=0,tones=0,prior=0,steps=atoi(argv[4]),split=0;
    u32 video=1,sound=1,previous=0,unique=1;
    for(unsigned ms=0;ms<steps;ms++){
        unsigned pos=(ms-2000)/800;
        int key=ms>=2000 && pos<strlen(argv[5]) && (ms-2000)%800<120 ? argv[5][pos]-48 : 0;
        t18g_run_us(1000,key);
        assert(!m->code_faults && !t18g_cow_fails());
        goal+=96000;
        assert(m->cpu.cycles>=goal && m->cpu.cycles-goal<400000);
        unsigned tone=t18g_tone_hz();
        if(tone!=prior){tones++;prior=tone;}
        sound=fold(sound,&tone,4);
        bool repeat;
        const u16 *p=t18g_take_view(&repeat);
        if(p){
            assert(!repeat);
            u32 picture=fold(1,p,32768);
            if(picture!=previous||!frames)unique=fold(unique,p,32768);
            previous=picture;
            video=fold(fold(video,&ms,4),p,32768);frames++;
        }
        if(getenv("SPLIT") && m->v.job && !(split&(1u<<m->v.job))){
            split|=1u<<m->v.job;
            assert(t18g_snapshot() && t18g_write_snapshot(argv[3]));
            t18g_close();start();assert(t18g_load(argv[3]));
            m=nest_live;
        }
    }
    assert(fold(1,cart,sizeof cart)==before && frames && m->v.fill);
    assert(t18g_snapshot() && t18g_write_snapshot(argv[3]));
    printf("unique=%08x audio=%08x ms=%u windows=%u frames=%u video=%08x tones=%u sound=%08x pc=%08x faults=%u split=%u\n",
        unique,sound,steps,m->v.count,frames,video,tones,sound,m->cpu.r[15],m->code_faults,split);
    t18g_close();
    return 0;
}
