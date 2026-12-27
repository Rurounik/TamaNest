// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <stddef.h>
#define T18_SRAM_SIZE 131072u
#define NR 0xf8000000u
#define CART 0x20000000u
#define MASTER 96000000u
typedef uint32_t u32;
typedef uint16_t u16;
typedef uint8_t u8;
typedef uint64_t u64;
typedef int32_t i32;
typedef int64_t i64;
typedef struct nest tg18_t;
/* On-disk TG18 v1 ABI. Pointers and scheduling accelerators are never serialized. */
typedef struct {
    u32 r[16],cpsr,spsr,bank_usr[7],fast[7],pair[4][2],saved[5],reserved;
    u64 cycles;
    u32 stopped,pad;
} arm7_t;
typedef struct { u64 origin; u32 count,pad; u64 expiry; } Counter;
typedef struct { u32 key,word; } Register;
typedef struct { u32 selected,index,command,address; u8 reply,status,extra,pad; u32 write,dummy,suspended; } Serial;
typedef struct {
    u32 version,base,hz,align;
    Counter timer[6];
    u32 irq,fiq;
    u64 event,epoch,ticks,half;
    u8 battery[256];
    i64 offset;
    u8 latch[8];
    u64 previous;
    i64 time_offset;
    u64 adc;
    u16 sample;
    u16 pad;
    Register mm[256];
    u32 used;
    Serial serial;
    u32 dirty;
    u8 lcd[34];
    u16 gap;
    u32 pixels;
    u64 scan;
    u32 period,frames,buttons,on;
    u8 fifo[64];
    u32 out,in;
    u64 tx;
    u32 queued,padding;
    u64 rx,txevent;
    u32 sent,boots;
    u64 pwm;
    u32 phase;
} Devices;
typedef struct {
    u8 request[80], stream[256], packet[40], nvram[16], fifo[8];
    u16 head,tail;
    u8 active,n,len,answer,command,stage,ack,phone,ready,last,adv,rx,high;
} Radio;
typedef struct {
    u32 fill,pixel,list,fb,blend,rgb,signature;
    u32 count,area,source,sequence,sampled,invalid,rawStore;
    u32 call[4],sp,lr,line,end,job;
    u8 layout,direct;
    bool pending;
    u32 raw_crc,pixel_crc,helper,helper_crc;
    u64 search,changed,started;
} Canvas;
struct nest {
    arm7_t cpu;
    Devices d;
    Canvas v;
    Radio radio;
    u64 goal,idle;
    u32 code_faults,irqv,fiqv,scale,calendar,watch_pc;
    u64 probe_step;
    bool io,probing,dma,query;
    void (*changed)(void *);
    bool (*window)(void *,u32,u32);
    void *user;
};
extern u8 *t18_sram;
extern const u8 *t18_fblk[128];
u8 t18_flash_rd(u32 a);
bool nest_program(u32 dst,u32 src,u32 bytes);
void t18_flash_prog(u32 a,u8 b);
void t18_flash_erase(u32 a,u32 n);
void tg18_link_out(const u8 *p,int n);
int tg18_link_ir_fast(void);
int tg18_link_ir_avail(void);
int tg18_link_ir_in(u8 *b);
void tg18_link_ir_arm(void);
void tg18_link_ir_out(u8 b);
unsigned tg18_link_ir_tx_room(void);
static inline u16 word16(const void *p){u16 v; memcpy(&v,p,2);return v;}
static inline u32 word32(const void *p){u32 v; memcpy(&v,p,4);return v;}
static inline u32 t18_sram_rd(u32 o,int n){
    u32 v=0;
    if(n>0 && n<=4 && o<=T18_SRAM_SIZE-(u32)n)memcpy(&v,t18_sram+o,n);
    return v;
}
static inline void t18_sram_wr(u32 o,u32 x,int n){
    if(n>0 && n<=4 && o<=T18_SRAM_SIZE-(u32)n)memcpy(t18_sram+o,&x,n);
}
static inline const u8 *map(u32 a,u32 n){
    u32 p=a-NR;
    if(p<T18_SRAM_SIZE && n<=T18_SRAM_SIZE-p)return t18_sram+p;
    p=a-CART;
    if(p>=8388608 || (p&65535)+n>65536 || !t18_fblk[p>>16])return NULL;
    return t18_fblk[p>>16]+(p&65535);
}
u32 nest_read(tg18_t *,u32,int);
void nest_write(tg18_t *,u32,u32,int);
void nest_execute(tg18_t *,u64);
int nest_query(tg18_t *,u32);
int nest_instruction(tg18_t *);
int nest_draw(tg18_t *);
void nest_detect(tg18_t *);
void nest_finished(tg18_t *);
void nest_flip(tg18_t *,u32,u32);
void nest_select(tg18_t *,bool);
u8 nest_spi(tg18_t *,u8);
void tg18_ble_connect(tg18_t *,int);
int tg18_ble_discoverable(tg18_t *);
int tg18_ble_from_phone(tg18_t *,const u8 *,int);
void tg18_init(tg18_t *);
void tg18_reset(tg18_t *);
void tg18_run_us(tg18_t *,u32,int);
void tg18_set_time(tg18_t *,int,int,int,int,int,int);
int tg18_ir_rx_enabled(tg18_t *);
int tg18_backlight(tg18_t *);
u32 tg18_tone_hz(tg18_t *);
int tg18_load_state(tg18_t *,const u8 *,u32);
int tg18_save_state(tg18_t *,u8 *,u32);
static inline u32 tg18_state_size(tg18_t *t){(void)t;return 2988;}
static inline u32 tg18_struct_size(void){return sizeof(tg18_t);}
static inline u64 tg18_cycles(tg18_t *t){return t->cpu.cycles;}
static inline arm7_t *tg18_cpu(tg18_t *t){return &t->cpu;}
static inline int tg18_power(tg18_t *t){return t->d.on;}
extern tg18_t *nest_live;
void nest_cache_clear(void);
void nest_cache_bind(void *,unsigned);
