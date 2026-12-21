/* Optional host A/B trial, no game data included. The supplied image is opened
 * read-only, with two independent RAM and flash instances. The portable core
 * has global memory pointers, so only one CPU executes at a time. */
#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "t18soc.h"
#include "t18_peer_turn.h"
static tn_turn turn[2];
static uint8_t ram[2][T18_SRAM_SIZE], flash[2][TG18_FLASH_SIZE], q[2][262144];
static unsigned side,rd[2],wr[2],vis[2],ms,holds[2];
static tg18_t *t[2];
static bool protect;
uint8_t t18_flash_rd(uint32_t a){return flash[side][a&(TG18_FLASH_SIZE-1)];}
void t18_flash_prog(uint32_t a,uint8_t b){flash[side][a&(TG18_FLASH_SIZE-1)]&=b;}
void t18_flash_erase(uint32_t a,uint32_t s){
    assert(s<=TG18_FLASH_SIZE&&a<=TG18_FLASH_SIZE-s);memset(flash[side]+a,255,s);
}
void tg18_link_out(const uint8_t*d,int n){(void)d;(void)n;}
void tg18_link_ir_arm(void){}
void tg18_link_ir_out(uint8_t b){
    if(protect)tn_turn_tx(&turn[side],b);
    assert(wr[1-side]<sizeof q[0]);
    q[1-side][wr[1-side]++]=b;
}
int tg18_link_ir_fast(void){return 1;}
unsigned tg18_link_ir_tx_room(void){return 32768;}
int tg18_link_ir_avail(void){return rd[side]<vis[side];}
int tg18_link_ir_in(uint8_t*b){
    if(!tg18_link_ir_avail())return 0;
    *b=q[side][rd[side]++];return 1;
}
unsigned tg18_link_ir_in_many(uint8_t*d,unsigned n){
    unsigned i=0;while(i<n&&tg18_link_ir_in(d+i))i++;return i;
}
static void selectdev(int i){
    side=i;t18_sram=ram[i];
    for(int j=0;j<128;j++)t18_fblk[j]=flash[i]+65536*j;
}
static void step(unsigned n,int a,int b){
    for(unsigned k=0;k<n;k+=2,ms+=2){
        for(int i=0;i<2;i++){
            selectdev(i);
            bool prev=turn[i].paused;
            if(protect && tn_turn_wait(&turn[i],vis[i]>rd[i],tg18_cycles(t[i]),TG18_MASTER_HZ,ms*1000LL)){
                if(!prev)holds[i]++;
                continue;
            }
            tg18_set_buttons(t[i],i?b:a);
            tg18_run_us(t[i],2000);
        }
        if(ms%10==0)for(int i=0;i<2;i++){
            vis[i]+=244;if(vis[i]>wr[i])vis[i]=wr[i];
        }
    }
}
static void rest(unsigned n){step(n,0,0);}
static void key(int a,int b){step(100,a,b);rest(500);}
static void both(int k,int n){while(n--)key(k,k);}
int main(int argc,char **argv){
    if(argc!=3&&argc!=4)return 2;
    protect=strcmp(argv[2],"on")==0;
    FILE*f=fopen(argv[1],"rb");assert(f);
    assert(fread(flash[0],1,TG18_FLASH_SIZE,f)==TG18_FLASH_SIZE);fclose(f);
    if(argc==4){
        f=fopen(argv[3],"rb");assert(f);
        assert(fread(flash[1],1,TG18_FLASH_SIZE,f)==TG18_FLASH_SIZE);fclose(f);
    }else memcpy(flash[1],flash[0],TG18_FLASH_SIZE);
    for(int i=0;i<2;i++){
        selectdev(i);t[i]=calloc(1,tg18_struct_size());assert(t[i]);
        tg18_init(t[i],flash[i],TG18_FLASH_SIZE);tg18_set_cpu_k(t[i],4);
    }
    /* Input timing is specific to Fantasy English and Wonder Garden. */
    rest(14000);both(2,1);both(1,10);both(2,4);rest(1500);
    key(0,1);both(2,2);rest(1000);key(0,1);both(2,9);rest(4000);
    both(2,18);rest(5000);both(2,6);rest(104000);both(2,1);rest(3000);
    both(2,1);rest(5000);both(2,1);rest(25000);both(2,1);rest(4000);
    both(2,1);rest(2000);both(1,4);both(2,1);rest(1400);
    both(2,1);rest(1000);both(2,1);rest(1700);
    assert(!wr[0]&&!wr[1]);ms=0;
    key(2,0);rest(14000);
    printf("Guard %s: transmitted %u / %u bytes, holds %u / %u, expirations %u / %u\n",
        argv[2],wr[1],wr[0],holds[0],holds[1],turn[0].expired,turn[1].expired);
    /* Evidence of the return transfer, not an assertion about game UI. */
    assert(wr[1]>40000 && (protect ? wr[0]>40000 : wr[0]<5000));
    assert(rd[0]==wr[0] && rd[1]==wr[1]);
    assert(!turn[0].expired&&!turn[1].expired);
    for(int i=0;i<2;i++)free(t[i]);
    return 0;
}
