// SPDX-License-Identifier: GPL-3.0-or-later
// Plus Color and Hexagontchi. The cartridge owns the handshake and outcome.
// Travel across the network once per native packet, never once per LED edge.
#pragma once
#include "tc.h"
#include <string.h>

enum { PC_BYTES=20, PC_EDGES=324, PC_WIRE=49, PC_MORE=-2 };
typedef struct {
    Emu *e;
    uint64_t origin;
    uint32_t start, last, deadline, press_until, next_ms;
    uint32_t edge[PC_EDGES];
    unsigned rx,tx;
    uint8_t data[PC_BYTES];
    char mode;
    int phase;
    bool first,started,running,fault,closed;
} PcLink;

static inline bool pc_carrier(char mode)
{
    return mode=='X' || mode=='Y';
}
static inline bool pc_id(const Emu *e)
{
    return e && e->dev.ir_gpio && e->dev.ir_gpio_rx_bit==3;
}
static inline bool pc_armed(const Emu *e)
{
    if(pc_id(e))return !e->stopped && e->cmu.mclk_hz==18432000;
    return e && e->dev.ir_gpio && !e->dev.nfc_pn512 && (e->ioram[0x274]&0x80) &&
        e->cmu.mclk_hz==20000000 && !e->stopped;
}
static inline char pc_mode(const Emu *e,bool hexa)
{
    // The HEXAGONTCHI entry sets this selector, TMGC+COLOR clears it.
    return hexa ? (e->a0ram[0x2de2]==1 ? 'H':'T') : 'C';
}
static inline void pc_reset(PcLink *p,Emu *e,char mode)
{
    memset(p,0,sizeof(*p));
    p->e=e;p->mode=mode;p->origin=e->cycles;p->next_ms=20000;p->rx=PC_EDGES;
}
// The wire uses microseconds. Deadlines use the original 20 MHz time
// base, while input edges and periph_next use the guest's own clock.
static inline uint32_t pc_time(const PcLink *p,uint32_t ticks)
{
    return pc_carrier(p->mode)?(uint32_t)((uint64_t)ticks*625/576):ticks;
}
static inline uint32_t pc_now(const PcLink *p)
{
    return pc_time(p,(uint32_t)(p->e->cycles-p->origin));
}
static inline void pc_mark(PcLink *p,int on,uint64_t cycle)
{
    if(p->fault)return;
    unsigned i=p->tx;
    if(i>=PC_EDGES || on!=(int)(!(i&1)) || cycle<p->origin){p->fault=true;return;}
    uint32_t t=(pc_time(p,(uint32_t)(cycle-p->origin))+10)/20,us=t-p->last;
    p->last=t;
    if(i==0){p->start=t;memset(p->data,0,PC_BYTES);}
    else if(i==1)p->fault=us<8000 || us>11500;
    else if(i==2)p->fault=us<1900 || us>3000;
    else if(i&1)p->fault=us<260 || us>(i==PC_EDGES-1?1600u:720u);
    else {
        unsigned bit=(i-4)/2;
        p->fault=us<490 || us>1710;
        if(us>1000)p->data[bit/8]|=(uint8_t)(1u<<(bit%8));
    }
    p->tx++;
}
static inline int pc_low(PcLink *p,uint64_t cycle)
{
    while(p->rx<PC_EDGES && cycle-p->origin>=p->edge[p->rx])p->rx++;
    return (int)(p->rx&1);
}
static inline uint64_t pc_next(PcLink *p,uint64_t cycle)
{
    pc_low(p,cycle);
    return p->rx<PC_EDGES ? p->edge[p->rx]-(cycle-p->origin):0;
}
static inline bool pc_valid(char mode,const uint8_t d[PC_BYTES])
{
    if(mode!='H' && mode!='C' && mode!='T' && !pc_carrier(mode))return false;
    if(d[0]!=((mode=='H'||mode=='Y')?0xad:0x8d))return false;
    unsigned sum=0;
    for(int i=0;i<19;i++)sum+=d[i];
    return (uint8_t)sum==d[19];
}
static inline int pc_hex(char c)
{
    if(c>='0'&&c<='9')return c-'0';
    if(c>='a'&&c<='f')return c-'a'+10;
    return -1;
}
static inline bool pc_unpack(PcLink *p,const char *in)
{
    uint32_t start=0;
    for(int i=1;i<9;i++){
        int v=pc_hex(in[i]);if(v<0)return false;
        start=(start<<4)|(unsigned)v;
    }
    if(start>11000000 || (start+5000u)*20u<=pc_now(p))return false;
    uint8_t d[PC_BYTES];
    for(int i=0;i<PC_BYTES;i++){
        int h=pc_hex(in[9+2*i]),l=pc_hex(in[10+2*i]);
        if(h<0 || l<0)return false;
        d[i]=(uint8_t)(h*16+l);
    }
    if(!pc_valid(p->mode,d) || (d[1]!=p->phase && !(p->phase==2 && d[1]==4)))return false;
    if(pc_carrier(p->mode)){
        // The original iD wakes later and needs extra carrier cycles on
        // the first poll. Lovely Melody shares the iD L timing.
        const bool orig=p->e->dev.ttbr_reset==0xc00000u && p->e->dev.sleep_flag==0xefcu;
        const uint32_t leader=orig?(p->phase?767u:833u):737u;
        const uint32_t mark=orig?39u:37u;
        // P03 counts carrier pulses. T16 channel 5 samples the first
        // burst every 10 ms. Centre it on a poll so a late wake cannot
        // discard the first half of the leader. No wall-clock delays.
        uint32_t at=(uint32_t)((uint64_t)(start+5000)*18432/1000);
        if(!p->phase){
            const T16 *timer=&p->e->t16[5];
            const uint32_t period=45u*4096u;
            uint32_t offset=(timer->counter*4096u+timer->accum+at)%period;
            at+=(period+(orig?30u:25u)*4096u-offset)%period;
        }
        // 36 kHz, LSB first. Leave one pulse of margin for IRQ latency.
        p->edge[0]=at;p->edge[1]=at+leader*256u;at+=(leader+181u)*256u;
        for(unsigned i=0;i<=160;i++){
            p->edge[2+i*2]=at;
            p->edge[3+i*2]=at+(i==160?91u:mark)*256u;
            if(i<160)at+=(mark+((d[i/8]>>(i%8))&1?102u:56u))*256u;
        }
    }else{
        // Preserve the local IR receiver's 5 ms propagation and 150 us stretch.
        // 9.6 ms leader, 2.43 ms space, then 160 bits, LSB first and stop mark.
        uint32_t t=start+5000;
        p->edge[0]=t*20;
        p->edge[1]=(t+9592+150)*20;
        t+=9592+2427;
        for(unsigned i=0;i<=160;i++){
            p->edge[2+i*2]=t*20;
            p->edge[3+i*2]=(t+(i==160?1188:457)+150)*20;
            if(i<160)t+=457+((d[i/8]>>(i%8))&1?1331:731);
        }
    }
    p->rx=0;
    p->phase=d[1]==3?6:d[1]+1;
    p->deadline=pc_time(p,p->edge[PC_EDGES-1])+(p->phase==6?2000000u:14400000u);
    return true;
}
static inline int pc_begin(PcLink *p,const char *in,int n)
{
    if(p->running || p->closed || p->fault)return -1;
    if(!p->started){
        if(n!=1 || (*in!='S'&&*in!='W') || !pc_armed(p->e))return -1;
        if(pc_carrier(p->mode) && *in!='W')return -1;
        p->started=true;
        p->first=*in=='S';
        if(!p->first)return 0;
        p->press_until=2200000;
        p->deadline=30000000;
    }else if(n==1 && *in=='Y' && p->first && p->phase==1){
        p->phase=0;
        p->deadline=pc_now(p)+32000000;
    }else if(n!=PC_WIRE || *in!='F' || p->phase==6 ||
             p->first!=((p->phase&1)!=0) || !pc_unpack(p,in))return -1;
    p->running=true;
    return PC_MORE;
}
static inline int pc_encode(PcLink *p,char out[PC_WIRE+1])
{
    static const char hex[]="0123456789abcdef";
    if(!pc_valid(p->mode,p->data) || (p->data[1]!=p->phase && !(p->phase==2 && p->data[1]==4)))return -1;
    out[0]='F';
    for(int i=0;i<8;i++)out[1+i]=hex[(p->start>>(28-4*i))&15];
    for(int i=0;i<PC_BYTES;i++){
        out[9+2*i]=hex[p->data[i]>>4];out[10+2*i]=hex[p->data[i]&15];
    }
    out[PC_WIRE]=0;
    p->tx=0;
    p->phase=p->data[1]==3?6:p->data[1]+1;
    p->running=p->phase==6;
    p->deadline=pc_now(p)+2000000;
    return PC_WIRE;
}
// Advance at most one guest millisecond. All Wi-Fi and UI waiting is outside
// this function, so wall-clock RTT cannot break a mark or trip a ROM timeout.
static inline int pc_step(PcLink *p,char out[PC_WIRE+1])
{
    Emu *e=p->e;
    if(!p->running || p->fault)return -1;
    if(pc_armed(e) || p->tx==PC_EDGES-1){
        unsigned keys=pc_now(p)<p->press_until?2:0;
        if(e->btn_mask!=keys)periph_buttons(e,(uint8_t)keys);
        if(tc_run(e,e->cycles+(pc_carrier(p->mode)?18432:20000)) || p->fault)return -1;
        while(pc_now(p)>=p->next_ms){periph_rtc_ms(e);p->next_ms+=20000;}
    }
    if(p->tx==PC_EDGES)return pc_encode(p,out);
    if(p->tx==PC_EDGES-1 && pc_now(p)<p->deadline)return PC_MORE;
    if(pc_carrier(p->mode) && p->phase==6 && !p->tx && pc_now(p)>=p->deadline){
        if(e->stopped || (e->ioram[0x277]&8) || (e->ioram[0x274]&0x80))return -1;
        p->closed=true;p->running=false;out[0]='A';return 1;
    }
    if(!pc_armed(e)){
        if(p->phase!=6 || p->tx || e->stopped || (e->ioram[0x274]&0x80))return -1;
        p->closed=true;p->running=false;out[0]='A';return 1;
    }
    if(pc_now(p)<p->deadline && !(p->phase==1 && !p->first && !p->tx && pc_now(p)+5600000u>=p->deadline))return PC_MORE;
    if(!p->first && p->phase==1 && !p->tx){
        // The first call can just wake the listener. Let the caller send
        // its native repeat, with its own clock and original retry limit.
        p->phase=0;p->running=false;out[0]='Y';return 1;
    }
    return -1;
}
