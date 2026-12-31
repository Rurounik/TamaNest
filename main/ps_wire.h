// SPDX-License-Identifier: GPL-3.0-or-later
// P's PLAY. The native UART still clocks every byte. Only discovery identities,
// the invitation, file data and per-player finish records cross the network.
#pragma once
#include "tc.h"
#include <string.h>
enum { PS_PART=476, PS_MAX=144, PS_UP=72, PS_BATCH=4, PS_MSG=4+PS_PART*PS_BATCH,
       PS_RUN=-2, PS_WAIT=0 };
enum { PS_FIND,PS_IDENT,PS_INVITE,PS_FETCH,PS_UPLOAD,PS_COLLECT,PS_HOST,PS_SEND,
       PS_DATA,PS_REPLAY,PS_CHECK,PS_END,PS_CLOSED };
typedef struct {
    Emu *e;
    unsigned tick,due,release,stage,scan,step,mask,final,requests,retries;
    uint16_t r,w,n;
    uint8_t seat,total,got[4],sent,parts,peer;
    bool started,closed,fault;
    uint8_t id[4][7],invite[36],end[4][17];
    uint8_t rx[512],tx[512],msg[PS_MSG+1];
    uint8_t files[3][PS_UP][PS_PART],group[PS_MAX][PS_PART];
} PsLink;

// Only INVITE (before pressing B) and GO PLAY (already listening).
static inline char ps_armed(const Emu *e)
{
    if(!e || e->stopped || e->cmu.mclk_hz!=18432000 || e->a0ram[0xe63]!=0x13)return 0;
    const uint8_t *a=e->a0ram;
    if(a[0xe64]==3 && a[0xe65]>=1 && a[0xe65]<=3 && (a[0xe66]==1 || a[0xe66]==2) &&
       !a[0xdb3] && !e->ioram[0xb15] && e->ioram[0x277]==12)return '1'+a[0xe65];
    return a[0xe64]==4 && a[0xdb3]==2 && e->ioram[0xb15]==1 && e->ioram[0x277]==4 ? 'W':0;
}
static inline char ps_wait_mode(const Emu *e)
{
    char m=ps_armed(e);
    return m && e->pc==(m=='W'?0x0250bdb2u:0x02517f1eu)?m:0;
}
static inline void ps_tx(PsLink *p,uint8_t b)
{
    if(p->n<sizeof p->tx)p->tx[p->n++]=b;
    else p->fault=true;
}
static inline int ps_avail(const PsLink *p){return p->tick>=p->release && p->r<p->w;}
static inline int ps_get(PsLink *p){return ps_avail(p)?p->rx[p->r++]:-1;}
static inline uint8_t ps_sum(const uint8_t *b,unsigned n)
{
    unsigned s=0;
    while(n--)s+=*b++;
    return (uint8_t)s;
}
static inline bool ps_packet(PsLink *p,int op,int seq,unsigned who,const void *data,unsigned len)
{
    if(p->r!=p->w || who>=p->total || len>PS_PART)return false;
    uint8_t *b=p->rx;
    memset(b,0,36+len);
    b[0]=2;b[1]=seq;b[6]=0x38;b[8]=op;
    if(who)memcpy(b+9,p->id[who],7);
    if(op!=0xd1 && op!=0xe8 && op!=0xe9 && op!=0xe4 && op!=0xe5)
        memcpy(b+16,p->id[0],7);
    if(op==0xd0)b[9]=p->scan;
    b[24]=len;b[25]=len>>8;
    if(data)memcpy(b+28,data,len);
    b[28+len]=op==0xee?p->end[who][0]:ps_sum(b+8,20+len);
    b[32+len]=3;b[33+len]=ps_sum(b,33+len);
    // tc_ir_out fires on the UART write. Let the final byte leave the
    // transmitter and the ROM arm RX before exposing the first reply.
    p->release=p->tick+(p->seat?0:3);
    p->r=0;p->w=36+len;
    return true;
}
static inline int ps_emit(PsLink *p,int cmd,int seat,int seq,bool last,const void *data,int n)
{
    uint8_t *b=p->msg;
    b[0]=cmd;b[1]=seat;b[2]=seq;b[3]=last;
    memcpy(b+4,data,n);
    return n+4;
}
static inline int ps_blocks(PsLink *p)
{
    unsigned count=p->seat?p->got[p->seat]:p->parts;
    if(p->sent<count){
        unsigned pos=p->sent,n=count-pos;
        if(n>PS_BATCH)n=PS_BATCH;
        p->sent+=n;
        return ps_emit(p,p->seat?'U':'V',p->seat,pos,p->sent==count,
                       p->seat?p->files[0][pos]:p->group[pos],n*PS_PART);
    }
    if(p->seat){p->stage=PS_DATA;return PS_WAIT;}
    if(++p->step<p->total)return ps_emit(p,'Z',p->step,0,true,p->end[p->step],17);
    p->stage=PS_CLOSED;
    p->msg[0]='A';
    return 1;
}
static inline int ps_start(PsLink *p,unsigned seat,unsigned total)
{
    if(total<2 || total>4 || seat>=total || p->started ||
       ps_armed(p->e)!=(seat?'W':'0'+(int)total))return -1;
    p->started=true;p->seat=seat;p->total=total;
    p->stage=seat?PS_FIND:PS_IDENT;
    p->due=2;
    return seat?PS_RUN:PS_WAIT;
}
static inline int ps_input(PsLink *p,int n)
{
    const uint8_t *b=p->msg,*d=b+4;
    if(n<5 || n>PS_MSG || !p->started)return -1;
    unsigned cmd=b[0],s=b[1],off=b[2],last=b[3],size=n-4;
    if(s>=p->total || last>1)return -1;
    unsigned bit=1u<<s,all=(1u<<p->total)-2;
    if(cmd=='D' && p->stage==PS_IDENT && s && size==7 && !off && last && !(p->mask&bit)){
        for(unsigned j=1;j<p->total;j++)if((p->mask&(1u<<j)) && !memcmp(p->id[j],d,7))return -1;
        memcpy(p->id[s],d,7);p->mask|=bit;
        if(p->mask!=all)return PS_WAIT;
        p->stage=PS_HOST;p->mask=0;
        return PS_RUN;
    }
    if(cmd=='I' && p->stage==PS_INVITE && !s && size==36 && !off && last &&
       (d[0]==1 || d[0]==2) && !d[1] && !d[2] && !d[3]){
        bool found=false;
        for(unsigned k=1;k<p->total;k++)if(!memcmp(d+8+7*k,p->id[p->seat],7))found=true;
        if(!found)return -1;
        memcpy(p->invite,d,36);memcpy(p->id[0],d+8,7);
        p->stage=PS_FETCH;p->due=p->tick+240;
        return PS_RUN;
    }
    if(cmd=='Z' && s==p->seat && s && p->stage==PS_DATA && p->parts && p->mask==1 &&
       size==17 && !off && last && d[1]==p->invite[0] && d[9]==p->total-1 && d[10] && d[10]<p->total){
        memcpy(p->end[s],d,17);
        p->stage=PS_REPLAY;p->step=0;p->due=p->tick+700;
        return PS_RUN;
    }
    if(size%PS_PART || size>PS_PART*PS_BATCH || (p->mask&bit))return -1;
    unsigned next=off+size/PS_PART;
    if(cmd=='U' && p->stage==PS_COLLECT && s && off==p->got[s] && next<=PS_UP){
        memcpy(p->files[s-1][off],d,size);p->got[s]=next;
        if(last)p->mask|=bit;
        if(p->mask!=all)return PS_WAIT;
        p->stage=PS_HOST;
        return PS_RUN;
    }
    if(cmd=='V' && p->stage==PS_DATA && !s && off==p->parts && next<=PS_MAX){
        memcpy(p->group[off],d,size);p->parts=next;
        if(last)p->mask=1;
        return PS_WAIT;
    }
    return -1;
}
// Host replies are replayed from data actually produced by the guests.
// An outgoing acknowledgement here is provisional. No game is committed
// until every ROM has verified its own transfer and left the UART session.
static inline int ps_host_frame(PsLink *p,unsigned len)
{
    uint8_t *b=p->tx;
    unsigned op=b[8],seq=b[1],s=1;
    if(op==0xd0 && !len){
        unsigned slot=p->scan++;
        if(slot && slot<p->total && !ps_packet(p,0xd1,255,slot,NULL,0))return -1;
        return PS_RUN;
    }
    if(op==0xe2 && len==PS_PART && p->total>2 && p->parts==seq && seq<PS_MAX){
        memcpy(p->group[p->parts++],b+28,len);
        return PS_RUN;
    }
    while(s<p->total && memcmp(b+9,p->id[s],7))s++;
    if(s==p->total)return -1;
    unsigned bit=1u<<s;
    switch(op){
    case 0xe8:
        if(len!=36 || b[28]!=p->e->a0ram[0xe66] || !ps_packet(p,0xe9,255,s,NULL,0))return -1;
        if(!p->invite[0]){
            memcpy(p->invite,b+28,36);memcpy(p->id[0],b+36,7);
            p->stage=PS_COLLECT;
            return ps_emit(p,'I',0,0,true,p->invite,36);
        }
        if(memcmp(p->invite,b+28,36))return -1;
        break;
    case 0xea:
        if(len || seq>=p->got[s] || !ps_packet(p,0xeb,seq+1==p->got[s]?255:seq,s,
            p->files[s-1][seq],PS_PART))return -1;
        break;
    case 0xe0:
        if(len!=PS_PART || p->total!=2 || seq!=p->parts || seq>=PS_MAX ||
           !ps_packet(p,0xe1,seq,s,NULL,4))return -1;
        memcpy(p->group[p->parts++],b+28,len);
        break;
    case 0xe4:
        if(len!=4 || b[28]!=p->parts || !ps_packet(p,0xe5,255,s,NULL,4))return -1;
        break;
    case 0xee:
        if(len || !p->parts || !ps_packet(p,0xef,255,s,NULL,0))return -1;
        p->end[s][0]=b[28];
        break;
    case 0xf0:
        if(len!=16 || !p->parts || b[28]!=p->invite[0] || b[36]!=p->total-1 ||
           !ps_packet(p,0xf1,255,s,NULL,0))return -1;
        memcpy(p->end[s]+1,b+28,16);p->final|=bit;
        break;
    default:return -1;
    }
    return PS_RUN;
}
static inline int ps_guest_frame(PsLink *p,unsigned len)
{
    uint8_t *b=p->tx;
    unsigned op=b[8],s=p->seat;
    if(p->stage==PS_FIND && op==0xd1 && !len){
        memcpy(p->id[s],b+9,7);p->stage=PS_INVITE;
        return ps_emit(p,'D',s,0,true,b+9,7);
    }
    if(memcmp(b+9,p->id[s],7))return -1;
    p->due=p->tick+6;
    if(p->stage==PS_FETCH){
        if(op==0xe9 && !len && !p->step){p->step=1;p->due=p->tick+210;return PS_RUN;}
        unsigned i=p->got[s];
        if(op!=0xeb || !p->step || len!=PS_PART || i>=PS_UP || (b[1]!=i && b[1]!=255))return -1;
        memcpy(p->files[0][i],b+28,len);
        p->got[s]++;
        if(b[1]==255)p->stage=PS_UPLOAD;
        return PS_RUN;
    }
    if(p->stage==PS_REPLAY && p->total==2 && op==0xe1 && len==4 && b[1]==p->step &&
       !ps_sum(b+28,4)){
        p->step++;
        return PS_RUN;
    }
    if(op==0xe5 && p->stage==PS_CHECK && len==4 && !ps_sum(b+28,4)){
        p->stage=PS_END;p->step=0;return PS_RUN;
    }
    if(op==0xef && !len && p->stage==PS_END && p->step==1){
        p->step=2;p->due=p->tick+300;return PS_RUN;
    }
    if(op==0xf1 && !len && p->stage==PS_END && p->step==3){
        p->final=1;return PS_RUN;
    }
    return -1;
}
static inline bool ps_guest_poll(PsLink *p)
{
    if(p->tick<p->due || p->n || ps_avail(p) || p->final)return true;
    unsigned s=p->seat;
    switch(p->stage){
    case PS_FIND:
        if(p->scan>=32)return false;
        if(!ps_packet(p,0xd0,255,0,NULL,0))return false;
        p->scan++;p->due=p->tick+31;
        return true;
    case PS_FETCH:
        if(!p->step){
            if(p->retries++>3)return false;
            p->due=p->tick+300;
            return ps_packet(p,0xe8,255,s,p->invite,36);
        }
        p->due=p->tick+300;
        return ps_packet(p,0xea,p->got[s],s,NULL,0);
    case PS_REPLAY:
        if(p->step<p->parts){
            unsigned seq=p->step;
            if(p->total>2)p->step++;
            p->due=p->tick+(p->total==2?300:100);
            return ps_packet(p,p->total==2?0xe0:0xe2,seq,p->total==2?s:0,p->group[seq],PS_PART);
        }
        if(p->total>2){
            p->stage=PS_CHECK;p->due=p->tick+300;
            uint8_t parts[4]={p->parts,0,0,0};
            return ps_packet(p,0xe4,255,s,parts,4);
        }
        p->stage=PS_END;p->step=0;
        break;
    case PS_CHECK:return false;
    default:break;
    }
    if(p->stage==PS_END){
        if(p->step==0){p->step=1;p->due=p->tick+300;return ps_packet(p,0xee,255,s,NULL,0);}
        if(p->step==2){p->step=3;p->due=p->tick+300;return ps_packet(p,0xf0,255,s,p->end[s]+1,16);}
        return false;
    }
    return true;
}
// One bounded quantum. Stop the virtual clock completely while waiting for
// a network message. Delays here are in emulated milliseconds.
static inline int ps_step(PsLink *p)
{
    if(p->stage==PS_UPLOAD || p->stage==PS_SEND)return ps_blocks(p);
    if(p->stage==PS_INVITE || p->stage==PS_COLLECT || p->stage==PS_DATA ||
       p->stage==PS_IDENT || p->stage==PS_CLOSED)return PS_WAIT;
    Emu *e=p->e;
    if(p->fault || !p->started || p->tick>=48000 || (p->seat && !ps_guest_poll(p)))return -1;
    uint8_t key=!p->seat && p->tick<110?2:0;
    if(e->btn_mask!=key)periph_buttons(e,key);
    if(tc_run(e,e->cycles+18433u) || p->fault)return -1;
    periph_rtc_ms(e);p->tick++;
    if(p->n>=28){
        unsigned len=p->tx[24]+256u*p->tx[25],size=36+len;
        if(size>512 || size<p->n)return -1;
        if(p->n==size){
            if(p->tx[0]!=2 || p->tx[size-4]!=3 || p->tx[size-3]!=ps_sum(p->tx,size-3))return -1;
            p->n=0;p->requests++;
            return p->seat?ps_guest_frame(p,len):ps_host_frame(p,len);
        }
    }
    if(p->requests && !e->ioram[0xb15]){
        if(p->r!=p->w || p->n || e->a0ram[0xdb3] || p->final!=(p->seat?1u:(1u<<p->total)-2))return -1;
        p->closed=true;p->step=0;
        if(!p->seat){p->stage=PS_SEND;return PS_RUN;}
        p->stage=PS_CLOSED;p->msg[0]='A';return 1;
    }
    return PS_RUN;
}
