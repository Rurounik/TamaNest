// SPDX-License-Identifier: GPL-3.0-or-later
// Private data never goes to the public CI. Drive both production UART
// clients with deterministic SIR bursts that exercise large OBEX-sized frames.
#define TN_ID_TASK 1
#include "id_wire.h"
IdLink *irl_id;
static char id_offer;
static uint32_t id_ctx;
static uint8_t id_kind;
static bool s_pg_on=true;
static bool irl_id_idle(void){return radio;}
uint8_t tc_ir_quiet,*tc_pg_page[1024];
int (*tc_big_erase)(Emu *,uint32_t);
int (*tc_ovl_evict)(Emu *);
uint8_t *(*tc_pg_wptr)(Emu *,uint32_t);
void tc_blk_update(Emu *e,uint32_t k){abort();}
static unsigned sent88,received88;
static unsigned turns88(void){
    const unsigned n[]={52,106,156,194};
    return n[scenario-9];
}
static uint8_t sir[1200];
static unsigned used,cursor,record88;
static void escaped(uint8_t b){
    if(b==192 || b==193 || b==125){sir[used++]=125;b^=32;}
    sir[used++]=b;
}
static void prepare88(unsigned t){
    unsigned max=turns88();
    used=cursor=0;
    for(unsigned f=0;f<id_frames(t);f++){
        sir[used++]=192;
        uint16_t sum=0xffff;
        unsigned n=t==max-2?2:t==max-1?10:t>12 && t%2==0?508:12;
        for(unsigned j=0;j<n;j++){
            uint8_t b=j==0?(t%2?4:5):j==1?(t==max-2?0x53:t==max-1?0x73:0x11):(t*43+j*11+f);
            sum^=b;
            for(int bit=0;bit<8;bit++)sum=(sum&1)?(sum>>1)^0x8408:sum>>1;
            escaped(b);
        }
        escaped((uint8_t)~sum);escaped((uint8_t)~(sum>>8));
        sir[used++]=193;
    }
    assert(used<=sizeof(sir));
}
static bool uart_tick(Emu *e,uint64_t until){
    IdLink *p=irl_id;
    e->cycles=until;
    assert(!radio && e==s_emu && e==p->e && tc_ir_quiet);
    if(!used)prepare88(record88);
    if(((record88&1)==0)==p->first){
        assert(!id_avail(p));
        if(p->tick>=200+record88*80)
            for(int n=0;n<8 && cursor<used;n++)id_tx(p,sir[cursor++]);
    }else{
        while(id_avail(p)){assert(cursor<used);int b=id_get(p);assert(b==sir[cursor]);cursor++;}
    }
    if(cursor==used){
        if(((record88&1)==0)==p->first)sent88++;else received88++;
        ++record88;cursor=used=0;
    }
    e->ioram[0xb15]=(record88<turns88());
    return false;
}
