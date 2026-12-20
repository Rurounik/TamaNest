/* Synthetic ARM UART echo program: exercises the real T18 CPU/SoC, not a toy ROM.
 * Platform injects a bounded, ordered stream each 2 ms; no game assets. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "t18soc.h"
#define N 4096u
static uint8_t ram[T18_SRAM_SIZE],flash[TG18_FLASH_SIZE],output[N];
static unsigned fast,produced,visible,received,tx_count,tx_room;
uint8_t t18_flash_rd(uint32_t a){return flash[a&(TG18_FLASH_SIZE-1)];}
void t18_flash_prog(uint32_t a,uint8_t b){flash[a&(TG18_FLASH_SIZE-1)]&=b;}
void t18_flash_erase(uint32_t a,uint32_t s){assert(a+s<=sizeof flash);memset(flash+a,255,s);}
void tg18_link_out(const uint8_t*d,int n){(void)d;(void)n;}
void tg18_link_ir_arm(void){}
void tg18_link_ir_out(uint8_t b){assert(tx_count<N&&tx_room);output[tx_count++]=b;tx_room--;}
int tg18_link_ir_fast(void){return fast;}
unsigned tg18_link_ir_tx_room(void){return tx_room;}
int tg18_link_ir_avail(void){return received<visible;}
int tg18_link_ir_in(uint8_t*b){
 if(!tg18_link_ir_avail())return 0;
 *b=(uint8_t)(received++*37u+19u);return 1;
}
unsigned tg18_link_ir_in_many(uint8_t*d,unsigned n){
 unsigned i=0;while(i<n&&tg18_link_ir_in(d+i))i++;return i;
}
static uint64_t run(unsigned mode,unsigned cpu_k,unsigned block,unsigned every){
 static const uint32_t code[]={
  0xe5903010, /* poll RX empty */
  0xe3130010,
  0x1afffffc,
  0xe5903000, /* get actual received byte */
  0xe5904010, /* poll TX full */
  0xe3140020,
  0x1afffffc,
  0xe5803000, /* transmit same byte */
  0xe2511001, /* remaining-- */
  0x1afffff5,
  0xeafffffe
 };
 fast=mode;produced=visible=received=tx_count=0;tx_room=32768;
 memset(output,0,sizeof output);
 tg18_t*t=calloc(1,tg18_struct_size());assert(t);
 t18_sram=ram;memset(ram,0,sizeof ram);
 for(unsigned i=0;i<128;i++)t18_fblk[i]=flash+65536u*i;
 tg18_init(t,flash,sizeof flash);
 memcpy(ram,code,sizeof code);
 arm7_t*c=tg18_cpu(t);
 arm7_reset(c,0xf8000000u);
 tg18_set_cpu_k(t,(int)cpu_k);
 c->r[0]=0xc0060000u;c->r[1]=N;
 c->cpsr|=ARM7_I|ARM7_F;
 arm7_write32(c,0xc0060008u,0x2000u);
 arm7_write32(c,0xc006000cu,tg18_sysclk(t)/115200u);
 uint64_t start=tg18_cycles(t);
 for(unsigned step=0;step<2000&&tx_count<N;step++){
  /* Model 244-byte ATT arrival per 2ms service; a finite queue, never
   * exposed mid-slice. TX room refreshes at the same service boundary. */
  if(produced<N&&step%every==0){unsigned n=N-produced;if(n>block)n=block;produced+=n;}
  visible=produced;tx_room=32768;
  tg18_run_cycles(t,tg18_cycles(t)+TG18_MASTER_HZ/500u);
 }
 assert(tx_count==N&&received==N&&c->r[1]==0);
 for(unsigned i=0;i<N;i++)assert(output[i]==(uint8_t)(i*37u+19u));
 uint64_t cycles=tg18_cycles(t)-start;
 printf("UART ARM echo %s, CPU %u%%, %u bytes/%u ms: %u intact bytes, %.1f guest ms, %llu idle ticks skipped\n",
        mode?"virtual FIFO":"legacy baud",400/cpu_k,block,2*every,N,cycles/96000.0,(unsigned long long)c->idle_skipped);
 free(t);return cycles;
}
int main(void){
 memset(flash,255,sizeof flash);
 uint64_t legacy=run(0,4,244,1),fast_ticks=run(1,4,244,1);
 assert(fast_ticks<legacy/2);
 printf("PASS actual T18 ARM/SoC synthetic UART echo: %.2fx less guest time (NOT physical BLE speed)\n",(double)legacy/fast_ticks);
 legacy=run(0,16,244,1);fast_ticks=run(1,16,244,1);
 assert(fast_ticks<legacy/2);
 printf("PASS at adaptive CPU 25%%: %.2fx less guest time (synthetic)\n",(double)legacy/fast_ticks);
 /* Small paced blocks, as observed in the R07 device log. */
 run(1,16,93,5);
 return 0;
}
