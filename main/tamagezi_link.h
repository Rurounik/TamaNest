// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "tamagezi.h"
#include "mix_now.h"

/* EN bank 8 enables the carrier for the entire heart menu. Opening it
 * alone must not start Wi-Fi. The two gift roles share one service.
 * Games and marriage keep their session after the heart countdown. */
static inline uint8_t tgz_service(const Tgz *m)
{
    const uint8_t *r=m->s.ram;
    if (r[0x80]!=0x85 || !(r[0x28]&8) || !m->s.lit || m->s.wait) return 0;
    unsigned scene=r[0x81]&127;
    if (scene==2) {
        /* $0a:61e7 receive, $0a:621a send. Both set the busy bit. */
        if (r[0x81]!=0x82 || !(r[0x92]&1) || !(r[0xae]&32)) return 0;
        return ((r[0xae]&10)==2 || (r[0xae]&10)==8) ? TGZ_NOW_GIFT : 0;
    }
    bool searching=(r[0x9a]&4) && (r[0x9e]&1);
    if (scene==1 && r[0x490]<5) {
        /* $08:46af clears the negotiation flag as the round begins.
         * Keep the same peer through the final score exchange. */
        unsigned page=r[0x82]&127;
        if (page && (page>1 || searching || (r[0x9f]&2)))
            return TGZ_NOW_BASE+r[0x490];
    }
    if (scene==3 && r[0x490]==15) {
        if (r[0x81]==3 && (searching || (r[0x9f]&2))) return TGZ_NOW_MARRY;
        if (r[0x81]==0x83 && (r[0xae]&1)) return TGZ_NOW_MARRY;
    }
    return 0;
}

typedef struct {
    int64_t started;
    unsigned sent,received,rejected,backoff_us;
    uint16_t rx_bits;
    uint8_t service,tx_byte,tx_parity,edges,ticks,phase;
    bool driving,closing,paired,failed,blocked;
} TgzWire;

/* A lost peer must not be replaced halfway through a bet or gift.
 * Return to the cartridge's selector before accepting a new peer.
 * The normal path leaves the worker time to drain the final ACK. */
static inline NestNowView tgz_wire_poll(TgzWire *w,uint8_t service,bool ready,int64_t now)
{
    if (!service) w->blocked=false;
    if (!w->service && service && !w->blocked)
        *w=(TgzWire){.service=service,.started=now};
    if (!w->service) return (NestNowView){0};
    if (!w->closing && service==w->service) {
        NestNowView v=tamagezi_now_poll(service,true,ready,false,now);
        bool lost=w->paired && (!v.paired ||
            (int32_t)((uint32_t)(now/1000)-v.seen_ms)>2400);
        w->paired=v.paired;
        if (!v.failed && !lost && (v.paired || now-w->started<33000000)) return v;
        w->failed=w->blocked=true;
    }
    NestNowView end=tamagezi_now_poll(w->service,false,false,w->failed,now);
    w->closing=end.closing;
    if (!w->closing) w->service=0;
    return (NestNowView){0};
}

/* Byte payload with the parity bit computed by the ROM at $466b.
 * The original PA3 interrupt checks it at $4825. */
static inline bool tgz_wire_accept(const Tgz *m,uint8_t service,uint8_t byte)
{
    const uint8_t *r=m->s.ram;
    if (service==TGZ_NOW_GIFT) {
        /* 40 item slots followed by the four denominations at $0a:682e.
         * A sender accepts only the receiver's native acknowledgement. */
        return (r[0xae]&8) ? byte<44 : byte==0xf9;
    }
    if ((r[0x9a]&4) && (r[0x82]==1 || r[0x81]==3)) {
        unsigned id=r[0x490];
        return byte==0xf0+id || byte==0xe0+id;
    }
    if (service==TGZ_NOW_MARRY)
        return (byte&0x78)==0x58 && (byte&7)<6;
    /* $08:497a adds 40 to a zero-based coin index (0..3 at $4aa4). */
    if (r[0x82]==0x81 && (byte&0xc0)==0x80) return (byte&63)<44;
    return true;
}

/* Model just the active burst. Idle IR ticks only reset the pulse
 * detector. $4885 runs the actual transmitter and counts RX intervals.
 * 16 ticks for the leader, then 8/12 for each MSB-first bit and parity.
 * Count these intervals inside the regular CPU budget, without delaying
 * the audio task, changing the guest clock or injecting button presses. */
static inline void tgz_wire_run(TgzWire *w,Tgz *m,int us,uint8_t keys,NestNowView peer)
{
    uint8_t *r=m->s.ram;
    if (w->driving && !(r[0x84]&1)) {
        w->driving=false;
        const uint8_t record[2]={w->tx_byte,(uint8_t)(0x5a|w->tx_parity)};
        if (peer.paired && peer.tx) {
            if (nest_ir_push(peer.tx,record,sizeof record)) w->sent++;
            else w->rejected++;
        }
    }
    if (!w->edges && !w->driving && !(r[0x84]&7) &&
        peer.paired && peer.rx && nest_ir_count(peer.rx)>=2) {
        uint8_t record[2];
        if (nest_ir_peek(peer.rx,record,2)==2) {
            nest_ir_consume(peer.rx,2);
            if ((record[1]&0xfe)==0x5a && tgz_wire_accept(m,w->service,record[0])) {
                /* Two copies of the same save can choose to transmit
                 * on every identical turn. Stagger one retry only when
                 * both are probing. The ROM still elects both roles. */
                if (peer.priority && (r[0x9a]&4) && (r[0x9f]&1) &&
                    record[0]==0xf0+r[0x490]) w->backoff_us=205000;
                w->rx_bits=((unsigned)record[0]<<1)|(record[1]&1);
                w->edges=11;
                w->ticks=0;
                w->received++;
            } else w->rejected++;
        }
    }
    while (us>0) {
        if (!(r[0x28]&8) || !m->s.lit || (r[0x84]&8)) {
            w->edges=0;
            w->driving=false;
            m->ir_irq=m->ir_low=0;
            break;
        }
        if (!w->edges && !(r[0x84]&3)) break;
        if (w->backoff_us && !(r[0x9a]&4)) w->backoff_us=0;
        if (w->backoff_us && (r[0x84]&1) && !w->driving && !w->edges &&
            (r[0x9f]&1) && r[0x466]==0xf0+r[0x490]) {
            unsigned n=w->backoff_us<(unsigned)us ? w->backoff_us : (unsigned)us;
            w->backoff_us-=n;
            tgz_run(m,n*(TGZ_HZ/1000000),keys);
            us-=(int)n;
            continue;
        }
        if (!w->phase && !m->ir_irq) {
            if (w->edges && !w->ticks) {
                if (w->edges==11) {
                    m->ir_irq=TGZ_IR_FALL;
                    w->ticks=16;
                } else {
                    m->ir_irq=TGZ_IR_RISE;
                    if (w->edges>1) w->ticks=(w->rx_bits & (1u<<(w->edges-2))) ? 12 : 8;
                }
                w->edges--;
            } else {
                if (w->ticks) w->ticks--;
                if (!w->driving && (r[0x84]&1) && !(r[0x84]&2)) {
                    w->driving=true;
                    w->tx_byte=r[0x466];
                    w->tx_parity=r[0x84]>>7;
                }
                m->ir_irq=TGZ_IR_TIMER;
            }
        }
        int n=us<125-w->phase ? us : 125-w->phase;
        w->phase=(w->phase+n)%125;
        tgz_run(m,n*(TGZ_HZ/1000000),keys);
        us-=n;
    }
    if (us) tgz_run(m,us*(TGZ_HZ/1000000),keys);
}
