// SPDX-License-Identifier: GPL-3.0-or-later
// iD and iD L use the 18.432 MHz UART. Each turn preserves the original
// byte times in guest milliseconds. Internet waits consume no guest time.
#pragma once
#include "tc.h"
#include <string.h>

enum { ID_WIRE=2432, ID_LIMIT=30000, ID_TURNS=768, ID_MORE=-2, ID_WAIT=0 };
typedef struct {
    Emu *e;
    uint16_t tick,due,turn,size,at,bytes;
    uint8_t rx[32],tx[16],r,w,n,frames,address;
    bool started,first,running,disc,final,closed,fault;
    char msg[ID_WIRE+1];
} IdLink;

static inline bool id_armed(const Emu *e)
{
    return e && !e->stopped && !e->dev.ir_gpio && !e->dev.nfc_pn512 &&
        (e->ioram[0x277]&8) && !e->ioram[0xb15] && e->cmu.mclk_hz==18432000;
}
// Recognise only peer STAND BY loops. X and Y use the Plus Color and
// Hexagontchi carrier protocol. Exclude DOWNLOAD and SPECIAL.
static inline char id_wait_mode(const Emu *e,uint32_t rv)
{
    if(!id_armed(e))return 0;
    uint32_t pc=e->pc,play,legacy,plus,sel;
    switch(rv){
    case 0x00c907fa: // iD
    case 0x00c939ea: { // Lovely Melody
        const bool melody=rv==0x00c939ea;
        if(pc==(melody?0xc94356:0xc91146))return 'I';
        if(pc!=(melody?0xc95624:0xc93884))return 0;
        // Both entries share a wait loop. Check the menu and the IR selector.
        unsigned item=e->dstram[melody?0x4a:0x4e];
        if(item==1 && e->dstram[0xae]==0)return 'X';
        if(item==2 && e->dstram[0xae]==1)return 'Y';
        return 0;
    }
    case 0x024ca8fe: play=0x24cbf1c;legacy=0x24cccbc;plus=0x24cdb22;sel=0x126;break;
    case 0x024ca942: play=0x24cbf92;legacy=0x24ccd32;plus=0x24cdb98;sel=0x12a;break;
    case 0x024caa72: play=0x24cc0ca;legacy=0x24cce6a;plus=0x24cdcd0;sel=0x12a;break;
    case 0x024bd18a: play=0x24be774;legacy=0x24bf542;plus=0x24c03ae;sel=0x103;break;
    case 0x024c14f6: play=0x24c2ae0;legacy=0x24c38ae;plus=0x24c471a;sel=0x103;break;
    default:return 0;
    }
    if(pc==plus)return 'X';
    if(pc==legacy)return 'V';
    if(pc!=play)return 0;
    switch(e->dstram[sel]){
    case 3:return 'L'; // Play
    case 4:return 'G'; // Give
    case 5:return 'R'; // Take
    case 6:return 'F'; // Photo
    default:return 'M'; // Native proposal, when enabled by the game
    }
}
static inline bool id_sender(const IdLink *p){return p->first==!(p->turn&1);}
static inline unsigned id_frames(unsigned turn){return turn==0?3:turn==2?2:1;}
static inline int id_hex(char c){return c>='0' && c<='9'?c-'0':c>='a' && c<='f'?c-'a'+10:-1;}
static inline void id_reset(IdLink *p,Emu *e){memset(p,0,sizeof(*p));p->e=e;}
static inline void id_tx(IdLink *p,uint8_t b)
{
    if(!p->running || !id_sender(p) || p->final || p->n>=15){p->fault=true;return;}
    p->tx[p->n++]=b;
    if(b==0xc1)p->frames++;
}
static inline int id_avail(const IdLink *p){return p->r!=p->w;}
static inline int id_get(IdLink *p){return id_avail(p)?p->rx[p->r++&31]:-1;}

// Verify the SIR wrapper before any remote data reaches the UART. FCS is
// the standard reflected IrLAP 16-bit frame check, including the trailer.
static inline bool id_check(IdLink *p)
{
    unsigned pos=5,frames=0,octets=0,beg=0,adr=0,ctrl=0,offer=0;
    bool inside=false,escape=false;
    uint16_t fcs=0xffff;
    while(pos<p->size){
        int n=id_hex(p->msg[pos++]);
        if(n<0 || pos+2u*n>p->size || (pos==6 && !n) || ++beg>700)return false;
        while(n--){
            int a=id_hex(p->msg[pos++]),b=id_hex(p->msg[pos++]);
            if(a<0 || b<0)return false;
            uint8_t v=(uint8_t)(16*a+b);
            if(!inside){
                if(v==0xff && p->turn<4)continue;
                if(v!=0xc0)return false;
                inside=true;offer=0;octets=0;fcs=0xffff;continue;
            }
            if(v==0xc1){
                if(escape || octets<4 || fcs!=0xf0b8)return false;
                inside=false;
                if(++frames==id_frames(p->turn) && (n || pos!=p->size))return false;
                continue;
            }
            if(v==0xc0)return false;
            if(escape){v^=32;escape=false;}
            else if(v==0x7d){escape=true;continue;}
            if(!octets)adr=v;
            if(octets==1)ctrl=v;
            if(octets==10)offer=v;
            if(++octets>1032)return false;
            fcs^=v;
            for(int j=0;j<8;j++)fcs=(fcs&1)?(fcs>>1)^0x8408:fcs>>1;
        }
    }
    if(inside || frames!=id_frames(p->turn) || p->turn>=ID_TURNS)return false;
    // The last frame of turn 2 is SNRM. After both device IDs the
    // initiator chooses a connection address for this exchange only.
    // UA must confirm it before either guest starts its local RR loop.
    if(p->turn==2){
        if(adr!=0xff || ctrl!=0x93 || octets<13 || (offer&1) || offer==0xfe)return false;
        p->address=(uint8_t)offer;
    }else if(p->turn==3){
        if(adr!=p->address || ctrl!=0x73 || octets<12)return false;
    }else if(p->turn>=4 && adr!=(p->address|!(p->turn&1)))return false;
    if(p->disc){
        if(adr!=p->address || ctrl!=0x73 || octets!=12)return false;
        p->final=true;
    }else if(ctrl==0x53){
        if(p->turn<16 || (p->turn&1) || octets!=4)return false;
        p->disc=true;
    }
    return true;
}
static inline int id_begin(IdLink *p,const char *in,int n)
{
    if(p->running || p->closed || p->fault || p->final)return -1;
    if(!p->started){
        if(n!=1 || (*in!='S' && *in!='W') || !id_armed(p->e))return -1;
        p->first=*in=='S';p->started=true;
        if(!p->first)return ID_WAIT;
    }else{
        if(n<6 || n>ID_WIRE || *in!='U' || id_sender(p))return -1;
        unsigned start=0;
        for(int i=1;i<=4;i++){
            int v=id_hex(in[i]);if(v<0)return -1;
            start=start*16+v;
        }
        if(start+6<p->tick || start>=ID_LIMIT)return -1;
        if(in!=p->msg)memcpy(p->msg,in,n);
        p->size=n;p->due=start+6;p->at=5;
        if(!id_check(p))return -1;
    }
    p->running=true;
    return ID_MORE;
}
// Queue at most one millisecond of bytes. Leave subsequent milliseconds on
// the wire buffer until the emulated receiver is ready for their timestamp.
static inline bool id_feed(IdLink *p)
{
    if(!p->at || p->tick<p->due)return true;
    unsigned n=id_hex(p->msg[p->at++]);
    if((uint8_t)(p->w-p->r)+n>32)return false;
    while(n--){
        int a=id_hex(p->msg[p->at++]),b=id_hex(p->msg[p->at++]);
        p->rx[p->w++&31]=(uint8_t)(16*a+b);
    }
    if(p->at==p->size){p->at=p->size=0;p->turn++;}
    return true;
}
static inline int id_step(IdLink *p)
{
    static const char hex[]="0123456789abcdef";
    Emu *e=p->e;
    if(!p->running || p->fault || p->tick>=ID_LIMIT || !id_feed(p))return -1;
    uint8_t key=p->first && p->tick<110?2:0;
    if(e->btn_mask!=key)periph_buttons(e,key);
    if(tc_run(e,e->cycles+18433u) || p->fault)return -1;
    periph_rtc_ms(e);
    unsigned ms=p->tick++;
    if(id_sender(p) && !p->final && (p->n || p->size)){
        if(!p->size){
            p->msg[0]='U';
            for(int i=0;i<4;i++)p->msg[1+i]=hex[(ms>>(12-4*i))&15];
            p->size=5;
        }
        if(p->size+1+2*p->n>ID_WIRE)return -1;
        p->msg[p->size++]=hex[p->n];
        for(int i=0;i<p->n;i++){
            p->msg[p->size++]=hex[p->tx[i]>>4];
            p->msg[p->size++]=hex[p->tx[i]&15];
        }
        p->n=0;
        if(p->frames>=id_frames(p->turn)){
            if(!id_check(p))return -1;
            int size=p->size;p->msg[size]=0;
            p->frames=p->size=0;p->turn++;
            p->running=p->final;
            return size;
        }
    }
    if(p->final && !p->at && !id_avail(p) && !e->ioram[0xb15]){
        p->running=false;p->closed=true;p->msg[0]='A';p->msg[1]=0;return 1;
    }
    if(p->turn>4 && !p->final && !e->ioram[0xb15])return -1;
    return ID_MORE;
}
