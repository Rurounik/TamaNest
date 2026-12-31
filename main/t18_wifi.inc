// SPDX-License-Identifier: GPL-3.0-or-later
// Included by t18_nest_link.c. The radio has been shut down. Only the
// emulator task touches the UART. The UI owns the transport between calls.
#include "t18_wifi.h"
#include <string.h>

// Guest time only. Time spent typing the PIN cannot arm a paused ROM.
unsigned t18link_wifi_age(void)
{
    if(!wait_cycle)return 0;
    uint64_t age=t18g_cycles()-wait_cycle;
    return age>=2ULL*T18G_HZ?2000u:(unsigned)age/(T18G_HZ/1000u);
}

static bool on_offer(void)
{
    // Wonder Garden enters the native wait screen and enables RX well
    // before the second UART setup. Expose the gesture on the first one.
    // Never wake ESP-NOW or accept a stale request outside the dispatcher.
    if(state==CLOSING || phone || completed || (state==IDLE && pending) || overflow || read_bytes ||
       (air.rx && nest_ir_count(air.rx)) || t18ble_on())return false;
    if(state==IDLE && !t18g_ir_rx_enabled())return false;
    char activity=t18g_ir_activity();
    if(!activity || t18g_ble_discoverable())return false;
    if(state==IDLE)return !sent_bytes && !saved;
    // Invite and Meets-to-M!X briefly disable RX for each discovery burst. Keep the offer
    // continuous while sending XIDs so an 800 ms A hold can finish.
    if((activity=='I' || activity=='L' || activity=='D') && (saved || sent_bytes))return true;
    return !sent_bytes && !saved && t18g_ir_rx_enabled();
}

bool t18link_wifi_ready(void)
{
    bool ready=on_offer();
    if(!ready)wait_cycle=0;
    else if(!wait_cycle)wait_cycle=t18g_cycles();
    return ready;
}

bool t18_wifi_begin(T18Wifi *w,bool host)
{
    if(state!=IDLE || w->active || (!w->mix_tick && !t18g_checkpoint()))return false;
    if(!w->mix_tick)w->activity=t18g_ir_activity();
    w->address=4;
    w->active=true;
    w->host=host;
    w->wait=!host;
    w->nout=1;
    nest_ir_init(&w->tx,w->txbuf);
    nest_ir_init(&w->rx,w->rxbuf);
    w->tx.capacity=w->rx.capacity=ON_CAP;
    air=(NestNowView){.tx=&w->tx,.rx=&w->rx,.paired=true};
    fast=true;
    w->press_ms=950;
    if(w->mix_tick)return true;
    // RX comes up before the ON/Meets wait handler. Prime the listener
    // alongside the initiator, never blocking the UI or delaying an
    // already-ready listener. Automatic discovery retains native timing.
    if(w->age_ms<1200 && w->activity!='I' && w->activity!='L' && w->activity!='D'){
        unsigned lead=1200-w->age_ms;
        if(!host)w->delay=lead;
        else if(lead>w->press_ms)w->press_ms=lead;
    }
    t18g_set_cpu_k(4);
    t18g_radio_busy(true);
    return true;
}
void t18_wifi_end(T18Wifi *w,bool keep)
{
    if(w->active){
        w->active=false;
        detach();
        if(w->mix_tick){pending=io=false;saved=overflow=sent_bytes=read_bytes=0;return;}
        t18g_checkpoint_end(keep);
        t18g_radio_busy(false);
        pending=io=false;
        completed=keep;
        armed=0;
        saved=overflow=sent_bytes=read_bytes=0;
    }
    // Let the local worker rediscover from WAITING after cancel or rollback.
    if(!w->mix_tick && !keep)armed=3;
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

// The initiator chooses a fresh IrLAP address, including after a visit.
// Keep 04/05 on the wire and at the other ROM. Translate just the host's
// SNRM offer and subsequent addresses, including locally resolved turns.
// The IAS channel can also close mid-GET. In that case its local turn
// offsets N(S)/N(R) by one, modulo 8. Never change the OBEX data.
static unsigned on_route(T18Wifi *w,uint8_t **frame,unsigned n,bool inbound,bool shift)
{
    uint8_t *p=*frame;
    if(!w->host)return n;
    unsigned at=0;
    if(!inbound && n>=28 && p[10]==0xc0 && p[11]==0xff && p[12]==0x3f){
        // A final discovery broadcast and SNRM share a single UART slice.
        const uint8_t *end=memchr(p,0xc1,n);
        if(!end)return 0;
        at=(unsigned)(end+1-p);
        if(at==n)return n;
    }
    while(at<n && p[at]==0xff)at++;
    if(at+6>n || p[at]!=0xc0 || p[n-1]!=0xc1)return 0;
    bool bind=!inbound && p[at+1]==0xff && p[at+2]==0x93;
    if(!bind && ((w->address==4 && !shift) || p[at+1]>=0xfe))return n;
    if(n>sizeof(w->adjusted)-8)return 0;
    unsigned j=at+1,words=0,stop[2]={0,0};
    uint8_t *out=w->adjusted,address=w->address;
    memcpy(out,p,j);
    uint16_t before=0xffff,after=0xffff,tail[2]={0,0};
    for(unsigned i=j;i<n-1;i++,words++){
        uint8_t v=p[i];
        if(v==0x7d){
            if(++i>=n-1)return 0;
            v=p[i]^0x20;
        }else if(v==0xc0 || v==0xc1)return 0;
        before=on_crc(before,v);
        if(bind && words==10){
            if((v&1) || v==0xfe)return 0;
            address=v;v=4;
        }else if(!bind && !words){
            if(v!=(inbound?4:(address|1)))return 0;
            v=inbound?address:5;
        }else if(!bind && words==1 && shift && !(v&1)){
            if(!(v&0x10))return 0;
            v=inbound?v+32:(v&0xf0)|((v+14)&14);
        }
        // Keep the offset and CRC immediately preceding the two FCS bytes.
        stop[0]=stop[1];stop[1]=j;
        tail[0]=tail[1];tail[1]=after;
        after=on_crc(after,v);
        if(v==0xc0 || v==0xc1 || v==0x7d){out[j++]=0x7d;v^=0x20;}
        out[j++]=v;
    }
    if(before!=0xf0b8 || words<(bind?13u:4u))return 0;
    w->address=address;
    *frame=out;
    return on_seal(out,stop[0],tail[0]);
}
static bool on_inject(T18Wifi *w,uint8_t *p,unsigned n,bool shift)
{
    n=on_route(w,&p,n,true,shift);
    return n && nest_ir_push(&w->rx,p,n);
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

/* Device IDs can also contain escaped octets after the first visit. */
static int on_xid_slot(const uint8_t *p,unsigned n)
{
    if(n<28 || p[10]!=0xc0 || p[11]!=0xff || p[12]!=0x3f)return -1;
    unsigned i=13;
    for(int j=0;j<11;j++){
        if(i>=n-1)return -1;
        int b=p[i++];
        if(b==0x7d){
            if(i>=n-1)return -1;
            b=p[i++]^0x20;
        }
        if(j==10)return b;
    }
    return -1;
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
    if(!on_inject(w,p,n,w->shift))return false;
    // The final XID broadcast and SNRM can share a UART slice. The
    // receiver needs time to re-arm after the broadcast, even on fast Wi-Fi.
    if(on_xid_slot(p,n)==0xff){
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

static bool on_tick(T18Wifi *w,uint8_t keys)
{
    w->ms++;
    if(w->mix_tick)return w->mix_tick(keys) && !overflow;
    t18g_run_us(1000,keys);
    return !overflow && !t18g_cow_fails() && !t18g_ble_discoverable();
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
        // Meets-to-M!X, Invite and the Gift surprise start discovery themselves.
        bool automatic=w->activity=='I' || w->activity=='s' || w->activity=='L' || w->activity=='D';
        if(!on_tick(w,w->host && !automatic && w->ms>=w->press_ms && w->ms<w->press_ms+120?2:0))return ON_ERROR;
        if(w->delay){w->delay--;continue;}
        unsigned n=nest_ir_count(&w->tx);
        if(w->final && w->idle>=32 && !n && !nest_ir_count(&w->rx))
            return received.last==0x73 && turn.last==0x53?ON_DONE:ON_ERROR;
        if(n==ON_CAP)return ON_ERROR;
        if(!n || w->txbuf[n-1]!=0xc1)continue;
        uint8_t *p=w->txbuf;
        if(!w->frames && w->host && automatic &&
           on_xid_slot(p,n)!=0){
            // Automatic modes start discovery without a second B.
            // Resume at the next full inquiry if the tap split a burst.
            w->tx.tail=w->tx.head=0;
            continue;
        }
        if(n<6 || nest_ir_count(&w->rx))return ON_ERROR;
        if(on_xid_slot(p,n)==0xff &&
           !memchr(p,0xc1,n-1))continue;
        w->tx.tail=w->tx.head=0;
        w->frames++;
        w->idle=0;
        // Give the TX interrupt time to re-arm RX before feeding even a
        // locally resolved response. No network waits count as guest time.
        rx_budget=0;
        if(!on_tick(w,0) || nest_ir_count(&w->tx))return ON_ERROR;
        if(!(n=on_route(w,&p,n,false,w->shift)))return ON_ERROR;
        if(w->check){
            if(!w->shift && w->host && n==10 && p[1]==5 && p[2]==w->expected[2] &&
               !memcmp(p+3,"\x80\x01\x02\x01",4)){
                uint8_t rr[8]={0xc0,4,(uint8_t)(0x11|(((p[2]&14)+2)<<4))};
                unsigned size=on_seal(rr,3,on_crc(on_crc(0xffff,4),rr[2]));
                if(!on_inject(w,rr,size,false))return ON_ERROR;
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
            if(!on_inject(w,w->expected,ack,false))return ON_ERROR;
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
