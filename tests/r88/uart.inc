// SPDX-License-Identifier: GPL-3.0-or-later
// Private data never goes to the public CI. Drive both production UART
// clients with deterministic SIR bursts that exercise large OBEX-sized frames.
#define TN_ID_TASK 1
#include "id_stream.h"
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
// Test-only OBEX objects. Use the measured lengths with deterministic dummy
// content. No guest code, private game data or saves in this network fixture.
static const unsigned lengths[][4]={
    {2668,2668,320,320},{2668,8512,320,320},{8520,8520,7360,7360},
    {8528,8528,16616,7360},{8520,8520,34980,7360},{8520,8520,7360,7360},
    {0}, // 15 uses the separate P's group protocol
    {8672,8656,8164,7368},{8656,8672,7368,8164},{8672,8656,7396,7368},
    {8672,8656,16796,16752},{8672,8656,22936,16752},
    {8672,8520,7396,7360},{8520,8672,7360,7396},
    {8656,8520,7368,7360},{8520,8656,7360,7368}
};
// Different native links on successive attempts. 0xc0, 0xc1 and
// 0x7d also exercise escaping on both the UART and discovery path.
static uint8_t test_address(void){
    static const uint8_t address[]={4,0x34,0x0e,0xc0,0x7c,0x9a,0,4,0xc0,0x7c,0x34,0x0e,4,4,4,4};
    return address[scenario-9];
}
static unsigned parts89(unsigned n){return (n+495)/496;}
static unsigned turns88(void){
    unsigned n=22;
    for(int i=0;i<4;i++)n+=2*parts89(lengths[scenario-9][i]);
    return n;
}
static uint8_t sir[1200];
static unsigned used,cursor,record88;
static void escaped(uint8_t b){
    if(b==192 || b==193 || b==125){sir[used++]=125;b^=32;}
    sir[used++]=b;
}
static unsigned object89(uint8_t *d,unsigned t){
    unsigned side=t&1;
    d[0]=test_address()+1-side;
    d[1]=16|(((t-6)/2&7)<<1)|(((t-5)/2&7)<<5);
    d[2]=3-side;d[3]=2+side;d[4]=1;d[6]=0;d[7]=3;
    unsigned i=t-14;
    for(unsigned j=0;j<4;j++){
        unsigned len=lengths[scenario-9][j],count=parts89(len);
        bool get=j&1;
        if(!i){
            d[5]=get?131:2;d[7]=get?24:29;
            if(!get){d[29]=195;d[32]=len>>8;d[33]=len;}
            return get?31:36;
        }
        if(!get && i==1){d[5]=144;return 10;}
        unsigned head=get?1:2;
        if(i>=head+2*count-get){i-=head+2*count-get;continue;}
        unsigned part=(i-head)/2;
        bool last=part+1==count;
        if((i-head)&1){
            d[5]=get?131:last?160:144;return 10;
        }
        unsigned n=last?len-496*part:496;
        d[5]=get?(last?160:144):(last?130:2);
        d[6]=(n+6)>>8;d[7]=n+6;d[8]=last?73:72;d[9]=(n+3)>>8;d[10]=n+3;
        for(unsigned k=0;k<n;k++)d[11+k]=t*43+k*11;
        return n+13;
    }
    if(i<2){d[5]=i?160:129;return 10;}
    assert(i<=3);
    d[1]=i==2?83:115;
    return i==2?4:12;
}
static void prepare88(unsigned t){
    used=cursor=0;
    for(unsigned f=0;f<id_frames(t);f++){
        uint8_t d[ID_FRAME]={0};
        unsigned n;
        if(t<4){
            n=14;d[0]=t%2?4:5;d[1]=17;
            for(int k=2;k<12;k++)d[k]=t*43+k*11+f;
            if(t==2 && f==1){d[0]=255;d[1]=0x93;d[10]=test_address();}
            if(t==3){d[0]=test_address();d[1]=0x73;}
        }else if(t<14)n=is_setup(t,test_address(),d);
        else n=object89(d,t);
        is_finish(d,n-2);
        sir[used++]=192;
        for(unsigned k=0;k<n;k++)escaped(d[k]);
        sir[used++]=193;
    }
    assert(used<=sizeof(sir));
}
static bool uart_tick(Emu *e,uint64_t until){
    IdLink *p=irl_id;
    e->cycles=until;
    assert(!radio && e==s_emu && e==p->e && tc_ir_quiet);
    if(record88>=turns88())return false;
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
