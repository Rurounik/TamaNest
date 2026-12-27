// SPDX-License-Identifier: GPL-3.0-or-later
/* SPI slave. A record length prefix lets the MCU fetch parts of one reply
 * without merging it into another. The phone and peer transports are external. */
#include "nest.h"
static bool queue(Radio *r,const u8 *p,unsigned n){
    if(!n||n>80||((r->tail-r->head)&65535)+n+1>256)return false;
    r->stream[r->tail++&255]=n;
    while(n--)r->stream[r->tail++&255]=*p++;
    return true;
}
static u8 *storage(Radio *r,u32 addr,unsigned n){
    for(unsigned i=0;i<2;i++){
        unsigned j=addr-(i?0xa50024b8:0xa50000f8);
        if(j<8&&n<=8-j)return r->nvram+8*i+j;
    }
    return NULL;
}
static void message(Radio *r){
    u8 *p=r->request;
    unsigned n=r->len;
    r->len=0;
    if(n<2)return;
    u8 out[64]={0};
    switch(p[0]){
    case 34:
        if(n>2)tg18_link_out(p+2,n-2);
        queue(r,(const u8[]){38,34,0},3);break;
    case 37:
        out[0]=33;out[1]=p[1];out[2]=n>34?32:n-2;
        memcpy(out+3,p+2,out[2]);queue(r,out,out[2]+3);
        if(p[1]==95||(p[1]==56&&r->last!=49))r->ready=r->adv=r->ack=r->stage=0;
        if(p[1]==49)r->adv=1;
        if(p[1]==64)r->ready=1;
        if(p[1]==62)queue(r,(const u8[]){38,255,17},3);
        r->last=p[1];break;
    case 86:
        if(n>=6){
            unsigned k=p[1]>52?52:p[1];
            out[0]=87;out[1]=(k+3)>>2;memcpy(out+4,p+2,4);
            u8 *s=storage(r,word32(p+2),k);
            if(s)memcpy(out+8,s,k);
            queue(r,out,8+k);
        }break;
    case 85:
        if(n>=8){
            u8 *s=storage(r,word32(p+4),n-8);
            if(s)memcpy(s,p+8,n-8);
            if(n>=12&&word32(p+4)==0x201f80){
                if(word32(p+8))r->stage=1;else if(r->stage==1)r->stage=2;
            }
        }break;
    case 1:
        if(n>=3){
            out[0]=4;out[1]=14;out[2]=word16(p+1)==0x201f?6:4;
            out[3]=1;out[4]=p[1];out[5]=p[2];queue(r,out,out[2]+3);
        }
    }
}
void nest_select(tg18_t *m,bool on){
    Radio *r=&m->radio;
    if(r->active==on)return;
    if(!on&&r->n>1&&(r->packet[0]&224)==160){
        unsigned add=r->n-1;
        if(r->len+add<=sizeof r->request){
            memcpy(r->request+r->len,r->packet+1,add);r->len+=add;
            if(r->len>=2){
                unsigned need=r->request[0]==85?8+4*r->request[1]:r->request[0]==34?2+r->request[1]:2;
                if(need>sizeof r->request)r->len=0;
                else if(r->len>=need)message(r);
            }
        }else r->len=0;
    }
    r->active=on;r->n=r->command=0;
}
u8 nest_spi(tg18_t *m,u8 b){
    Radio *r=&m->radio;
    if(!r->active||r->n>=sizeof r->packet)return 0;
    r->packet[r->n++]=b;
    if(r->n==1){
        if(b==172 && r->ack<255)r->ack++;
        unsigned reply=0;
        if((b&224)==96)r->command=b&31;
        else if(b==11){
            reply=(r->ack>=4||r->stage==2)?0x8400:r->stage?0x8000:0x8040;
            if(r->phone&&r->ready)reply|=4;
        }else if(b==9&&r->head!=r->tail){
            unsigned left=r->stream[r->head&255];reply=(left>31?31:left)<<6;
        }
        r->high=reply>>8;r->answer=reply;return 0;
    }
    if(r->command){
        --r->command;
        if(r->head==r->tail)return 0;
        u8 *len=&r->stream[r->head&255];
        u8 v=r->stream[(r->head+1)&255];
        if(*len>1){r->stream[(r->head+1)&255]=*len-1;r->head++;}
        else r->head+=2;
        return v;
    }
    return r->n==2?r->high:r->n==3?r->answer:0;
}
void tg18_ble_connect(tg18_t *m,int on){m->radio.phone=on!=0;}
int tg18_ble_discoverable(tg18_t *m){return m->radio.ready||m->radio.adv;}
int tg18_ble_from_phone(tg18_t *m,const u8 *data,int n){
    if(n<=0||n>60)return 1;
    Radio *r=&m->radio;
    if(((r->tail-r->head)&65535)+n>160)return 0;
    u8 msg[62]={34,(u8)n};memcpy(msg+2,data,n);return queue(r,msg,n+2);
}
