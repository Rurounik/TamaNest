// SPDX-License-Identifier: GPL-3.0-or-later
// Included by t18_nest_link.c. The radio has been shut down. Only the
// emulator task touches the UART. The UI owns the transport between calls.
#include "t18_wifi.h"
#include <string.h>

bool t18link_wifi_ready(void)
{
    if((state!=ACTIVE && state!=OPENING) || phone || t18ble_on() ||
       overflow || read_bytes || completed || (air.rx && nest_ir_count(air.rx)) ||
       t18g_ble_discoverable())return false;
    char activity=t18g_ir_activity();
    // Invite briefly disables RX for each discovery burst. Keep the offer
    // continuous while sending XIDs so an 800 ms A hold can finish.
    if(activity=='I' && (saved || sent_bytes))return true;
    return activity && !sent_bytes && !saved && t18g_ir_rx_enabled();
}

bool t18_wifi_begin(T18Wifi *w,bool host)
{
    if(state!=IDLE || w->active || !t18g_checkpoint())return false;
    w->activity=t18g_ir_activity();
    w->active=true;
    w->host=host;
    w->wait=!host;
    w->nout=1;
    nest_ir_init(&w->tx,w->txbuf);
    nest_ir_init(&w->rx,w->rxbuf);
    w->tx.capacity=w->rx.capacity=ON_CAP;
    air=(NestNowView){.tx=&w->tx,.rx=&w->rx,.paired=true};
    fast=true;
    t18g_set_cpu_k(4);
    t18g_radio_busy(true);
    return true;
}
void t18_wifi_end(T18Wifi *w,bool keep)
{
    if(w->active){
        w->active=false;
        detach();
        t18g_checkpoint_end(keep);
        t18g_radio_busy(false);
        pending=io=false;
        completed=keep;
        armed=0;
        saved=overflow=sent_bytes=read_bytes=0;
    }
    // Let the local worker rediscover from WAITING after cancel or rollback.
    if(!keep)armed=3;
}

// IrLAP frame check sequence, over unescaped bytes.
static uint16_t on_crc(uint16_t f,uint8_t b)
{
    f^=b;
    for(int j=0;j<8;j++)f=(f>>1)^((f&1)?0x8408:0);
    return f;
}
static unsigned on_seal(uint8_t *p,unsigned n,uint16_t f)
{
    f=~f;
    for(int i=0;i<2;i++){
        uint8_t b=f;
        if(b==0xc0 || b==0xc1 || b==0x7d){p[n++]=0x7d;b^=0x20;}
        p[n++]=b;
        f>>=8;
    }
    p[n++]=0xc1;
    return n;
}

// The initiator can release its separate IAS channel mid-GET. If a burst
// is already in flight, consume that supervisory exchange locally. Only
// the initiator's N(S) and its peer's N(R) then differ by one, modulo 8.
// Verify the original FCS first. Do not touch OBEX or unnumbered frames.
static unsigned on_number(uint8_t *p,unsigned n,bool inbound)
{
    if(n<6 || p[0]!=0xc0 || (p[2]&1))return n;
    if(p[1]!=(inbound?4:5) || (p[2]&0x11)!=0x10 || n>1090)return 0;
    uint8_t ctrl=inbound?p[2]+32:(p[2]&0xf0)|((p[2]+14)&14);
    uint16_t before=0xffff,after=0xffff;
    unsigned stop[2]={0,0};
    for(unsigned i=1;i<n-1;i++){
        uint8_t b=p[i];
        unsigned start=i;
        if(b==0x7d){
            if(++i>=n-1)return 0;
            b=p[i]^0x20;
        }
        before=on_crc(before,b);
        stop[0]=stop[1];stop[1]=start;
    }
    if(before!=0xf0b8 || stop[0]<3)return 0;
    p[2]=ctrl;
    for(unsigned i=1;i<stop[0];i++){
        uint8_t b=p[i];
        if(b==0x7d)b=p[++i]^0x20;
        after=on_crc(after,b);
    }
    return on_seal(p,stop[0],after);
}

// A full non-final OBEX PUT or GET body always requires just a Continue
// or a GET with empty headers. Supply that turn locally, but require the
// other ROM to produce the IDENTICAL bytes before accepting another body.
// Never infer a final response, user selection, payload, or activity result.
static unsigned on_ack(const uint8_t *p,unsigned n,uint8_t *out)
{
    if(n<511 || p[0]!=0xc0 || (p[2]&0x11)!=0x10 || p[5]!=1 ||
       p[7]!=1 || p[8]!=0xf6 || p[9]!=0x48 || p[10]!=1 || p[11]!=0xf3)return 0;
    bool put=p[1]==5 && p[3]==3 && p[4]==2 && p[6]==2;
    if(!put && !(p[1]==4 && p[3]==2 && p[4]==3 && p[6]==0x90))return 0;
    uint8_t seq=0x10|((p[2]>>4)&14)|(((p[2]&14)+2)<<4);
    uint8_t b[10]={p[1]^1,seq,p[4],p[3],1,put?0x90:0x83,0,3};
    uint16_t f=0xffff;
    out[0]=0xc0;
    for(unsigned i=0;i<8;i++){out[i+1]=b[i];f=on_crc(f,b[i]);}
    return on_seal(out,9,f);
}

static bool on_receive(T18Wifi *w)
{
    if(!w->pos)w->pos=1;
    if(w->nin>ON_CAP || w->nin<=w->pos || w->in[0]>3)return false;
    uint8_t *p=w->in+w->pos;
    uint8_t *end=memchr(p,0xc1,w->nin-w->pos);
    if(!end || end-p<5)return false;
    unsigned n=(unsigned)(end-p)+1;
    w->pos+=n;
    if(w->shift){
        if(n>1090)return false;
        memcpy(w->adjusted,p,n);
        unsigned m=on_number(w->adjusted,n,true);
        if(!m || !nest_ir_push(&w->rx,w->adjusted,m))return false;
    }else if(!nest_ir_push(&w->rx,p,n))return false;
    // The final XID broadcast and SNRM can share a UART slice. The
    // receiver needs time to re-arm after the broadcast, even on fast Wi-Fi.
    if(n>=28 && p[10]==0xc0 && p[11]==0xff && p[12]==0x3f && p[23]==0xff){
        if(w->pos>=w->nin || w->frames!=1)return false;
        w->delay=55;
        return true;
    }
    w->check=on_ack(p,n,w->expected);
    if(!w->check && (w->pos!=w->nin || w->in[0]==1))return false;
    if(w->pos==w->nin){
        if((w->in[0]==1)!=(w->check!=0))return false;
        if(w->in[0]==2){
            if(w->host || n!=6 || memcmp(p,"\xc0\x05\x53",3))return false;
            w->disc=true;
        }else if(w->in[0]==3){
            if(!w->host || !w->disc || n<6 || memcmp(p,"\xc0\x04\x73",3))return false;
            w->final=true;
        }
        w->pos=w->nin=0;
    }
    w->wait=false;
    w->idle=0;
    return true;
}

static int on_advance(T18Wifi *w)
{
    for(unsigned slice=0;slice<48;slice++){
        if(w->wait && !w->delay){
            if(!w->nin)return ON_READ;
            if(!on_receive(w))return ON_ERROR;
        }
        if(++w->idle>15500 || w->ms>48000)return ON_ERROR;
        rx_budget=nest_ir_count(&w->rx);
        tx_budget=ON_CAP-nest_ir_count(&w->tx);
        // Only the creator presses native B. Each side confirmed in the UI.
        t18g_run_us(1000,w->host && w->activity!='I' && w->ms>=950 && w->ms<1070?2:0);
        w->ms++;
        if(overflow || t18g_cow_fails() || t18g_ble_discoverable())return ON_ERROR;
        if(w->delay){w->delay--;continue;}
        unsigned n=nest_ir_count(&w->tx);
        if(w->final && w->idle>=32 && !n && !nest_ir_count(&w->rx))
            return received.last==0x73 && turn.last==0x53?ON_DONE:ON_ERROR;
        if(n==ON_CAP)return ON_ERROR;
        if(!n || w->txbuf[n-1]!=0xc1)continue;
        uint8_t *p=w->txbuf;
        if(!w->frames && w->host && w->activity=='I' &&
           (n<28 || p[10]!=0xc0 || p[11]!=0xff || p[12]!=0x3f || p[23]!=0)){
            // The native Invite starts discovery without a second B.
            // Resume at the next full inquiry if the tap split a burst.
            w->tx.tail=w->tx.head=0;
            continue;
        }
        if(n<6 || nest_ir_count(&w->rx))return ON_ERROR;
        if(n>=28 && p[10]==0xc0 && p[11]==0xff && p[12]==0x3f && p[23]==0xff &&
           !memchr(p,0xc1,n-1))continue;
        w->tx.tail=w->tx.head=0;
        w->frames++;
        w->idle=0;
        // Give the TX interrupt time to re-arm RX before feeding even a
        // locally resolved response. No network waits count as guest time.
        rx_budget=0;
        t18g_run_us(1000,0);
        w->ms++;
        if(nest_ir_count(&w->tx) || t18g_cow_fails())return ON_ERROR;
        if(w->shift && !(n=on_number(p,n,false)))return ON_ERROR;
        if(w->check){
            if(!w->shift && w->host && n==10 && p[1]==5 && p[2]==w->expected[2] &&
               !memcmp(p+3,"\x80\x01\x02\x01",4)){
                uint8_t rr[8]={0xc0,4,(uint8_t)(0x11|(((p[2]&14)+2)<<4))};
                unsigned size=on_seal(rr,3,on_crc(on_crc(0xffff,4),rr[2]));
                if(!nest_ir_push(&w->rx,rr,size))return ON_ERROR;
                w->shift=true;
                continue;
            }
            if(n!=w->check || memcmp(p,w->expected,n))return ON_ERROR;
            w->check=0;
            w->wait=true;
            continue;
        }
        if(n>ON_CAP-w->nout)return ON_ERROR;
        memcpy(w->out+w->nout,p,n);
        w->nout+=n;
        unsigned ack=on_ack(p,n,w->expected);
        if(ack){
            if(!nest_ir_push(&w->rx,w->expected,ack))return ON_ERROR;
            if(w->nout<=ON_CAP-1040)continue;
            w->out[0]=1;
        }else{
            w->wait=true;
            w->out[0]=0;
            if(turn.last==0x53){
                if(!w->host || w->frames<8)return ON_ERROR;
                w->out[0]=2;
                w->disc=true;
            }else if(w->disc){
                if(w->host || turn.last!=0x73 || received.last!=0x53)return ON_ERROR;
                w->out[0]=3;
                w->final=true;
            }
        }
        return ON_WRITE;
    }
    return ON_MORE;
}
void t18_wifi_step(void *context)
{
    T18Wifi *w=context;
    if(w->result==ON_WRITE)w->nout=1;
    w->result=w->final && !w->host?ON_DONE:on_advance(w);
}
