/* SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once
#include "tn4u/tn4u_core.h"
#include <string.h>
#include <stddef.h>

/* Each toy handles its own short NFC-DEP timeouts. The network carries
 * complete, unmodified application records in alternating directions. */
enum { U4_ERROR=-1, U4_MORE, U4_READ, U4_WRITE, U4_DONE, U4_MAX=49152, U4_CHUNK=2048 };
typedef struct {
    Emu *e;
    unsigned ticks, delay, pos, size, turn;
    int role;
    uint8_t activity, pending, seq;
    bool atr, sent, ack, started, closed;
    uint8_t reply[64], data[U4_MAX];
} U4Link;

static inline int u4_role(char m)
{
    return m=='r'?0:(m=='l' || m=='m'?-1:1);
}

static inline char u4_mode(uint8_t activity,int radio)
{
    if(radio<0)return activity==6?'m':activity==4?'l':0;
    return radio && activity>=2 && activity<=7 ? "gdsxap"[activity-2] : 0;
}

static inline uint32_t u4_length(const uint8_t *p)
{
    return p[0]|p[1]<<8|p[2]<<16|(uint32_t)p[3]<<24;
}

static inline unsigned u4_count(const U4Link *u){return u->activity==2?2:6;}

static inline bool u4_record(const U4Link *u)
{
    const uint8_t *p=u->data;
    static const uint8_t op[]={0,0,0xa0,0x20,0x22,0x24,0x28,0x26};
    if(u->activity<2 || u->activity>7 || u->turn>=u4_count(u))return false;
    bool payload=u->turn==2 || u->turn==3;
    unsigned kind=u->activity==2 || payload?op[u->activity]:u->turn<2?0:0x90;
    return u->size>=262 && u->size<=U4_MAX && p[98]==kind+(u->turn&1) &&
           (u->activity==2?u->size==364:payload || u->size==262) &&
           u4_length(p)==u->size-4 && !memcmp(p+4,"TAMAGO",6) &&
           u4_length(p+76)==u->size-4 && p[80]==u->activity;
}

static inline bool u4_accept(U4Link *u,unsigned n)
{
    u->size=n;
    return !u->pos && !u->ack && u4_record(u);
}

// Both players can select the same sending activity. After confirmation
// only, let the joiner's ROM back out to its normal passive NFC listener.
// C can cancel a choice, never buy, give, or accept a marriage. Work in
// short slices and preserve the PN512 along with the guest on rollback.
static inline int u4_listen(Emu *e,unsigned *elapsed,bool (*idle)(Emu *))
{
    if(!*elapsed)tc_dep_checkpoint();
    for(unsigned i=0;i<24;i++){
        unsigned t=(*elapsed)++;
        if(t>=12500 || e->stopped)return U4_ERROR;
        bool ready=idle(e);
        uint8_t key=!ready && t>=420 && ((t-420)%180)<80 ? 4:0;
        if(key!=e->btn_mask)periph_buttons(e,key);
        if(ready)return U4_DONE;
        unsigned hz=e->cmu.mclk_hz?e->cmu.mclk_hz:20000000;
        if(tc_run(e,e->cycles+hz/1000+1))return U4_ERROR;
        periph_rtc_ms(e);
    }
    return U4_MORE;
}

static inline bool u4_start(U4Link *u,Emu *e,char mode,uint8_t activity)
{
    int role=u4_role(mode);
    if(activity<2 || activity>7 ||
       (role?u4_mode(activity,role)!=mode:(activity==4 || activity==6)) ||
       !tc_dep_begin(e,mode=='l' && tc_tn4u_field_ready()?0:role))return false;
    memset(u,0,offsetof(U4Link,data));
    u->e=e;
    u->role=role;
    u->activity=activity;
    u->started=true;
    periph_buttons(e,0);
    return true;
}

static inline int u4_step(U4Link *u)
{
    static const uint8_t atr[17]={17,0xd4,0,0xf0,0x40,0xf8,0xf7,0xf6,0xf5,0xf4,0xf3,0xf0,0x40};
    Emu *e=u->e;
    if(!u->started || u->closed || u->ticks>180000)return U4_ERROR;
    // Yield to the UI regularly, including on a ROM that stops responding.
    for(int i=0;i<240;i++){
        uint8_t b[64];
        unsigned n=tc_dep_take(b);
        if(n){
            // The UI can park just before the native 100 ms ATR retry.
            // Answer a fresh poll locally until the first application byte.
            // Never rewind or repeat a record once the transfer has begun.
            if(n==17 && b[1]==0xd4 && b[2]==0 && u->role>0 && !u->turn && !u->pos){
                u->atr=false;
                u->pending=0;
            }
            if(b[0]!=n || n<4 || u->pending)return U4_ERROR;
            u->delay=0;
            if(!u->atr){
                if(u->role>0){
                    if(n!=17 || b[1]!=0xd4 || b[2]!=0)return U4_ERROR;
                    memcpy(u->reply,b,17);
                    u->reply[0]=18;u->reply[1]=0xd5;u->reply[2]=1;
                    u->reply[17]=0;
                    u->pending=18;
                }else if(!u->sent || n!=18 || b[1]!=0xd5 || b[2]!=1)return U4_ERROR;
                u->atr=true;
            }else if(b[1]==0xd4 && b[2]==6){
                if(u->ack || n<=4 || b[3]!=((u->pos/60)&3) ||
                   ((u->turn&1)==0)!=(u->role>0))return U4_ERROR;
                if(!u->pos){
                    if(n<8 || u4_length(b+4)>U4_MAX-4)return U4_ERROR;
                    u->size=u4_length(b+4)+4;
                }
                if(u->pos+n-4>u->size || (n!=64 && u->pos+n-4!=u->size))return U4_ERROR;
                memcpy(u->data+u->pos,b+4,n-4);
                u->pos+=n-4;
                memcpy(u->reply,"\x04\xd5\x07",3);
                u->reply[3]=b[3];
                u->pending=4;
            }else if(u->ack && n==4 && b[1]==0xd5 && b[2]==7 && b[3]==u->seq){
                u->ack=false;
                if(u->pos==u->size){
                    u->pos=u->size=0;
                    u->turn++;
                }
            }else return U4_ERROR;
        }
        if(u->delay>=10){
            int role=tc_dep_role();
            if(u->pending && role>0 && tc_dep_give(u->reply,u->pending)){
                bool complete=u->pending==4 && u->pos==u->size;
                u->pending=0;
                u->delay=0;
                if(complete){
                    if(!u4_record(u))return U4_ERROR;
                    u->turn++;
                    u->pos=0;
                    return U4_WRITE;
                }
            }else if(!u->atr && !u->sent && role<0 && tc_dep_give(atr,sizeof atr)){
                u->sent=true;
                u->delay=0;
            }else if(u->atr && !u->ack && !u->pending && role<0 &&
                     ((u->turn&1)==0)==(u->role<=0) && u->turn<u4_count(u) &&
                     u->delay>=(u->pos?10u:50u)){
                if(!u->size)return U4_READ;
                n=u->size-u->pos;
                if(n>60)n=60;
                b[0]=n+4;b[1]=0xd4;b[2]=6;b[3]=u->seq=(u->pos/60)&3;
                memcpy(b+4,u->data+u->pos,n);
                if(tc_dep_give(b,n+4)){
                    u->pos+=n;
                    u->ack=true;
                    u->delay=0;
                }
            }else if(u->turn==u4_count(u) && u->delay>=120 && tc_dep_finished()){
                tc_tn4u_field(e,false);
                u->closed=true;
                return U4_DONE;
            }
        }
        if(!(u->ticks%10))periph_rtc_ms(e);
        if(tc_run(e,e->cycles+3000) || e->stopped)return U4_ERROR;
        u->ticks++;
        u->delay++;
    }
    return U4_MORE;
}
