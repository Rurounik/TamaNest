// SPDX-License-Identifier: GPL-3.0-or-later
// R90. Two independent IrLAP clocks. Keep discovery, game objects, completed
// PUT replies, disconnect and commit end-to-end. Terminate only deterministic
// link traffic here. The other ROM must produce the expected response too.
#pragma once
#include "id_wire.h"
enum { ID_BIN=3584, ID_FRAME=509, ID_MAGIC=0x89 };
enum { IS_PUT,IS_WRITE,IS_OK,IS_GET,IS_READ,IS_BYE,IS_BYE_OK,IS_DISC,IS_UA,IS_DONE };
typedef struct {
    uint8_t buf[ID_BIN+1],frame[ID_FRAME];
    unsigned pos,size,pending,serial,stage,object,cont,seq[2],length,total;
    bool binary;
} IdStream;

static inline unsigned is_be(const uint8_t *v){return v[0]*256u+v[1];}
static inline uint16_t is_fcs(const uint8_t *d,unsigned len)
{
    uint16_t r=0xffff;
    for(unsigned i=0;i<len;i++){
        r^=d[i];
        for(int j=0;j<8;j++)r=(r&1)?(r>>1)^0x8408:r>>1;
    }
    return (uint16_t)~r;
}
static inline void is_finish(uint8_t *d,unsigned len){
    uint16_t sum=is_fcs(d,len);
    d[len]=(uint8_t)sum;d[len+1]=(uint8_t)(sum>>8);
}
// Only called on a single outgoing SIR frame already checked by id_step.
static inline unsigned is_unwrap(const char *wire,int n,uint8_t *d)
{
    unsigned len=0;
    bool escape=false;
    for(int i=5;i<n;){
        int count=id_hex(wire[i++]);
        while(count--){
            int v=id_hex(wire[i])*16+id_hex(wire[i+1]);i+=2;
            if(escape){v^=32;escape=false;}
            else if(v==0x7d){escape=true;continue;}
            else if(v==192 || v==193)continue;
            if(len>=ID_FRAME)return 0;
            d[len++]=(uint8_t)v;
        }
    }
    return len;
}
// Feed the emulated receiver at the local UART rate, entirely in guest time.
static inline int is_inject(IdLink *p,uint8_t *d,unsigned len)
{
    static const char hex[]="0123456789abcdef";
    char *s=p->msg;
    unsigned when=p->tick+3,n=5,at=0,count=0;
    s[0]='U';
    for(int j=1;j<5;j++)s[j]=hex[(when>>(16-4*j))&15];
    for(unsigned i=0;i<=len+1;i++){
        unsigned b=!i?192:i==len+1?193:d[i-1];
        bool escape=i && i<=len && (b==125 || b==192 || b==193);
        for(int k=escape;k>=0;k--){
            unsigned a=k?125:escape?b^32:b;
            if(!count)at=n++;
            s[n++]=hex[a>>4];s[n++]=hex[a&15];s[at]=hex[++count];
            if(count==8)count=0;
        }
    }
    return id_begin(p,s,(int)n);
}
_Static_assert(2*(ID_FRAME*2+2)+(ID_FRAME*2+9)/8+5<=ID_WIRE,"escaped SIR frame");

// Negotiation after native address discovery. Both sides verify their own
// RR, IrLMP, IAS TinyTP selector query and OBEX CONNECT before sending data.
static inline unsigned is_setup(unsigned turn,uint8_t address,uint8_t *d)
{
    static const uint8_t size[]={2,2,6,6,30,15,7,7,12,12};
    static const uint8_t pkt[][29]={
        {17},{17},{16,0x80,1,1,0},{48,0x81,0,0x81,0},
        {50,0,1,0x84,4,'O','B','E','X',19,'I','r','D','A',':','T','i','n','y','T','P',':','L','s','a','p','S','e','l'},
        {82,1,0,0x84,0,0,1,0,2,1,0,0,0,3},
        {84,0x83,2,1,0,1},{0x74,0x82,3,0x81,0,1},
        {0x76,3,2,0,0x80,0,7,16,0,1,0xfc},{0x96,2,3,1,0xa0,0,7,16,0,1,0xfc}
    };
    unsigned i=turn-4;
    d[0]=address|!(turn&1);
    memcpy(d+1,pkt[i],size[i]-1);
    is_finish(d,size[i]);
    return size[i]+2;
}
static inline unsigned is_ctrl(IdStream *f,unsigned side)
{
    return 16|(f->seq[side]<<1)|(f->seq[1-side]<<5);
}
static inline void is_advance(IdStream *f,unsigned side)
{
    f->seq[side]=(f->seq[side]+1)&7;
}
static inline unsigned is_reply(IdStream *f,uint8_t address,uint8_t *d)
{
    unsigned side=f->cont==0x90;
    d[0]=address|!side;d[1]=is_ctrl(f,side);
    d[2]=3-side;d[3]=2+side;d[4]=1;d[5]=f->cont;d[6]=0;d[7]=3;
    is_finish(d,8);
    is_advance(f,side);f->cont=0;
    return 10;
}
static inline bool is_primary(unsigned stage)
{
    return stage==IS_PUT || stage==IS_WRITE || stage==IS_GET || stage==IS_BYE || stage==IS_DISC;
}
// Check the actual OBEX lengths on both consoles. A locally produced
// CONTINUE can grant credit for more data but never accepts the object.
static inline bool is_object(IdStream *f,uint8_t address,uint8_t *d,unsigned n,bool remote)
{
    unsigned side=!is_primary(f->stage);
    if(n<4 || d[0]!=(address|!side))return false;
    if(f->stage==IS_DISC || f->stage==IS_UA){
        if(n!=(side?12u:4u) || d[1]!=(side?0x73:0x53))return false;
        f->stage++;return true;
    }
    if(n<10 || (d[1]&17)!=16 || d[2]!=3-side || d[3]!=2+side ||
       d[4]!=1 || is_be(d+6)!=n-7)return false;
    unsigned ctrl=is_ctrl(f,side);
    if(remote){d[1]=ctrl;is_finish(d,n-2);}
    else if(d[1]!=ctrl)return false;
    is_advance(f,side);
    switch(f->stage){
    case IS_PUT:
        if(n!=36 || d[5]!=2 || d[29]!=0xc3 || is_be(d+30))return false;
        f->length=is_be(d+32);f->total=0;f->cont=0x90;f->stage=IS_WRITE;
        return f->length!=0;
    case IS_WRITE: case IS_READ:{
        bool last=d[5]==(side?0xa0:0x82);
        if(n<13 || (!last && (n!=ID_FRAME || d[5]!=(side?0x90:2))) ||
           d[8]!=(last?0x49:0x48) || is_be(d+9)!=n-10)return false;
        f->total+=n-13;
        if(f->total>65535 || (!side && f->total>f->length))return false;
        if(!last){f->cont=side?0x83:0x90;return true;}
        if(!side && f->total!=f->length)return false;
        if(!side)f->stage=IS_OK;
        else f->stage=++f->object==2?IS_BYE:IS_PUT;
        return true;
    }
    case IS_OK:case IS_BYE_OK:
        if(n!=10 || d[5]!=0xa0)return false;
        f->stage++;return true;
    case IS_GET:
        if(n!=31 || d[5]!=0x83)return false;
        f->total=0;f->stage=IS_READ;return true;
    case IS_BYE:
        if(n!=10 || d[5]!=0x81)return false;
        f->stage=IS_BYE_OK;return true;
    default:return false;
    }
}
// Half-duplex. A record is 89, block index, then length-prefixed frames
// (big endian, with the native FCS). A block never crosses an object boundary.
static inline int is_next(IdStream *f,IdLink *p)
{
    if(p->turn<4)return ID_WAIT;
    uint8_t *d=f->frame;
    unsigned n;
    if(p->turn<14)n=is_setup(p->turn,p->address,d);
    else if(f->cont)n=is_reply(f,p->address,d);
    else{
        if(!f->size)return ID_WAIT;
        if(f->pos+2>f->size)return -1;
        n=is_be(f->buf+f->pos);f->pos+=2;
        if(n<4 || n>ID_FRAME || f->pos+n>f->size)return -1;
        memcpy(d,f->buf+f->pos,n);f->pos+=n;
        if(d[0]!=(p->address|!p->first) || is_fcs(d,n)!=0x0f47 ||
           !is_object(f,p->address,d,n,true))return -1;
        if(f->pos==f->size)f->pos=f->size=0;
        else if(!f->cont)return -1;
    }
    return is_inject(p,d,n);
}
static inline int is_begin(IdStream *f,IdLink *p,const char *in,int n)
{
    if(!p->started){
        if(n==1 && (*in=='s' || *in=='w')){
            f->seq[0]=f->seq[1]=4;
            return id_begin(p,*in=='s'?"S":"W",1);
        }
        return -1;
    }
    if(p->turn<4)return id_begin(p,in,n);
    if(p->running || p->closed || f->size || f->pending || f->cont ||
       n<8 || n>ID_BIN || (uint8_t)in[0]!=ID_MAGIC ||
       (uint8_t)in[1]!=f->serial || f->serial>=255)return -1;
    if(in!=(char *)f->buf)memcpy(f->buf,in,n);
    f->serial++;f->pos=2;f->size=(unsigned)n;
    return is_next(f,p);
}
static inline int is_step(IdStream *f,IdLink *p)
{
    f->binary=false;
    if(!p->running)return is_next(f,p);
    int r=id_step(p);
    if(r<=0 || p->turn<=4)return r;
    if(r==1)return f->stage==IS_DONE && !f->size && !f->pending ? 1:-1;
    uint8_t *d=f->frame;
    unsigned n=is_unwrap(p->msg,r,d);
    if(n<4 || d[0]!=(p->address|p->first))return -1;
    uint8_t expected[34];
    if(p->turn<=14){
        if(n!=is_setup(p->turn-1,p->address,expected) || memcmp(d,expected,n))return -1;
        return ID_MORE;
    }
    // The primary can issue an independent IrLMP disconnect for IAS.
    // Its RR changes only this local sequence number, never the object.
    if(n==8 && p->first && d[1]==is_ctrl(f,0) &&
       d[2]==128 && d[3]==1 && d[4]==2 && d[5]==1){
        is_advance(f,0);d[0]=p->address;d[1]=17|(f->seq[0]<<5);
        is_finish(d,2);return is_inject(p,d,4);
    }
    if(f->cont){
        if(n!=is_reply(f,p->address,expected) || memcmp(d,expected,n))return -1;
        return ID_MORE;
    }
    if(f->size || f->serial>=255 || !is_object(f,p->address,d,n,false))return -1;
    if(!f->pending){
        f->buf[0]=ID_MAGIC;f->buf[1]=(uint8_t)f->serial;
        f->pending=2;
    }
    unsigned at=f->pending;
    if(at+2+n>ID_BIN)return -1;
    f->buf[at]=(uint8_t)(n>>8);f->buf[at+1]=(uint8_t)n;
    memcpy(f->buf+at+2,d,n);f->pending=at+2+n;
    if(f->cont && f->pending+2+ID_FRAME<=ID_BIN)return ID_MORE;
    f->binary=true;f->serial++;r=(int)f->pending;f->pending=0;
    return r;
}
