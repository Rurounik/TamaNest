// SPDX-License-Identifier: GPL-3.0-or-later
// Live network harness only. Replace the guest UART with deterministic test
// patterns. Use the production menu, TLS jobs, protocol engine and relay.
// Private cartridge runs exercise the real CPU separately, with networking off.
#define TN_PS_TASK 1
#include "ps_wire.h"
PsLink *irl_ps;
static unsigned ps_verified;

static void ps_synthetic(PsLink *p,int op,int seq,int dest,int len)
{
    uint8_t b[512]={2};
    b[1]=seq;b[6]=0x38;b[8]=op;b[9]=dest;b[24]=len;b[25]=len>>8;
    if(op==0xe8){
        b[28]=1;
        for(int i=0;i<4;i++)b[36+7*i]=i;
    }
    if(op==0xeb || op==0xe2)for(int i=0;i<len;i++)b[28+i]=(uint8_t)(i*13+dest);
    if(op==0xe4)b[28]=63;
    if(op==0xf0){b[28]=1;b[36]=3;b[37]=dest;}
    b[28+len]=ps_sum(b+8,20+len);b[32+len]=3;b[33+len]=ps_sum(b,33+len);
    for(int i=0;i<36+len;i++)ps_tx(p,b[i]);
}
static bool ps_fake_uart(Emu *e,uint64_t until)
{
    PsLink *p=irl_ps;
    assert(!radio && e==s_emu && e==p->e && tc_ir_quiet && p->total==4);
    e->cycles=until;
    unsigned seat=p->seat;
    e->ioram[0xb15]=1;
    if(p->r<p->w && !ps_avail(p))return false;
    int rx=ps_avail(p)?p->rx[8]:0,seq=p->rx[1];
    if(rx==0xe2 || rx==0xeb){
        int src=rx==0xe2?0:p->rx[9];
        for(int i=0;i<PS_PART;i++)assert(p->rx[28+i]==(uint8_t)(i*13+src));
        ps_verified++;
    }
    while(ps_avail(p))ps_get(p);
    if(p->final==(seat?1:14)){
        e->ioram[0xb15]=0;e->a0ram[0xdb3]=0;
        return false;
    }
    if(seat){
        switch(rx){
        case 0: case 0xe2:break;
        case 0xd0:ps_synthetic(p,0xd1,255,seat,0);break;
        case 0xe8:ps_synthetic(p,0xe9,255,seat,0);break;
        case 0xea:ps_synthetic(p,0xeb,seq==25?255:seq,seat,PS_PART);break;
        case 0xe4:ps_synthetic(p,0xe5,255,seat,4);break;
        case 0xee:ps_synthetic(p,0xef,255,seat,0);break;
        case 0xf0:ps_synthetic(p,0xf1,255,seat,0);break;
        default:abort();
        }
    }else{
        unsigned i=p->requests;
        if(i<4)ps_synthetic(p,0xd0,255,0,0);
        else if(i<7)ps_synthetic(p,0xe8,255,i-3,36);
        else if(i<85)ps_synthetic(p,0xea,(i-7)%26,1+(i-7)/26,0);
        else if(i<148)ps_synthetic(p,0xe2,i-85,0,PS_PART);
        else if(i<151)ps_synthetic(p,0xe4,255,i-147,4);
        else if(i<154)ps_synthetic(p,0xee,255,i-150,0);
        else if(i<157)ps_synthetic(p,0xf0,255,i-153,16);
        else abort();
    }
    return false;
}
