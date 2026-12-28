// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "dmc.h"
#include "mix_now.h"

/* Only the GPCE4 worker touches this state. The radio owns the ESP-NOW
 * driver and exchanges bytes through the two existing SPSC rings. */
typedef struct {
    int64_t started,idle_since,request_until,reserved_until,pulse_until;
    unsigned sent,received,rejected;
    uint8_t service,packet[DMC_PACKET];
    bool driving,pending,closing,failed,held,asked,grant;
} DcWire;

/* Native records always start with 0x44. Two one-byte controls reserve the
 * first turn. Only a local B edge can request a turn or trigger a B pulse.
 * If both press at once, the transport session IDs break the tie. */
enum { DC_REQUEST_TURN=0xf8, DC_GRANT_TURN=0xf9 };

static inline uint8_t dc_wire_keys(DcWire *w,uint8_t keys,int64_t now)
{
    const bool press=(keys&2) && !w->held;
    w->held=(keys&2)!=0;
    if(!w->service || w->closing || w->idle_since)return keys;
    if(keys&4){
        w->request_until=w->pulse_until=0;
        w->asked=w->grant=false;
        return keys;
    }
    if(now>=w->request_until){w->asked=false;w->request_until=0;}
    if(press && !w->sent && !w->received && !w->driving &&
       now>=w->reserved_until && !w->request_until)
        w->request_until=now+1500000;
    return (keys&~2u) | (now<w->pulse_until ? 2u : 0u);
}

static inline void dc_wire_input(DcWire *w,Dmc *guest,NestNowView v,int64_t now)
{
    uint8_t tag;
    if(!v.rx || !nest_ir_peek(v.rx,&tag,1))return;
    if(tag==DC_REQUEST_TURN || tag==DC_GRANT_TURN){
        nest_ir_consume(v.rx,1);
        if(w->sent || w->received || w->driving || now<w->reserved_until)return;
        if(tag==DC_REQUEST_TURN){
            if(w->request_until && v.priority)return;
            w->grant=true;
        }else{
            if(!w->asked || !w->request_until)return;
            w->pulse_until=now+100000;
        }
        w->reserved_until=now+1100000;
        w->request_until=0;
        w->asked=false;
        return;
    }
    uint8_t bytes[DMC_PACKET];
    if(nest_ir_peek(v.rx,bytes,sizeof bytes)!=sizeof bytes)return;
    if(dmc_contact_write(guest,w->service,bytes))w->received++;
    else w->rejected++;
    nest_ir_consume(v.rx,sizeof bytes);
}

static inline void dc_wire_close(DcWire *w,int64_t now,bool aborting)
{
    NestNowView v=digimon_now_poll(w->service,false,false,aborting,now);
    w->closing=v.closing;
    if(!v.closing)w->service=0;
}

static inline void dc_wire_poll(DcWire *w,Dmc *guest,DmcPins pins,
                                bool memory_ready,int64_t now)
{
    if(w->closing){dc_wire_close(w,now,false);return;}
    if(!w->service){
        if(!pins.service)return;
        *w=(DcWire){.started=now,.service=pins.service,.held=w->held};
    }
    /* IOB3 stays in output mode for roughly 200 ms, far longer than
     * a 1..5 ms worker slice. Capture the eight native words only on
     * release, including the last turn (which leaves RX disabled). */
    if(w->driving && !pins.driving){
        if(w->pending || !dmc_contact_read(guest,w->service,w->packet))w->rejected++;
        else w->pending=true;
    }
    w->driving=pins.driving;
    if(pins.service==w->service || pins.driving)w->idle_since=0;
    else if(!w->idle_since)w->idle_since=now;
    /* Cover short turnarounds, then let the worker drain the final ACK. */
    if(w->idle_since && (now-w->idle_since>=30000 || pins.service)){
        dc_wire_close(w,now,false);
        return;
    }
    NestNowView v=digimon_now_poll(w->service,true,memory_ready || now-w->started>=100000,false,now);
    w->failed=v.failed;
    if(v.paired && (int32_t)((uint32_t)(now/1000)-v.seen_ms)>1000){
        dc_wire_close(w,now,true);
        return;
    }
    if(!v.paired || !v.tx)return;
    if(pins.service==w->service && pins.ready)dc_wire_input(w,guest,v,now);
    if(w->grant){
        const uint8_t tag=DC_GRANT_TURN;
        if(nest_ir_push(v.tx,&tag,1))w->grant=false;
    }else if(w->request_until && !w->asked && !w->sent && !w->received){
        const uint8_t tag=DC_REQUEST_TURN;
        w->asked=nest_ir_push(v.tx,&tag,1);
    }
    if(w->pending && nest_ir_push(v.tx,w->packet,DMC_PACKET)){
        w->pending=false;
        w->sent++;
    }
}
