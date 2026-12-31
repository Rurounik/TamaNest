// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "dmc.h"
#include "digivice.h"
#include "mix_now.h"

/* Exactly one cartridge owns a contact at a time. */
typedef struct { Dmc *dmc; Digivice *dv; } DcGuest;

/* Only the emulation worker touches this state. The radio owns the ESP-NOW
 * driver and exchanges bytes through the two existing SPSC rings. */
typedef struct {
    int64_t started,idle_since,request_until,reserved_until,pulse_until,release_at;
    unsigned sent,received,rejected;
    uint8_t service,packet[DMC_PACKET];
    bool driving,pending,closing,failed,held,asked,grant;
} DcWire;

/* The native headers never start with F8/F9. Reserve the first turn
 * only after a local confirm edge (B on all five families).
 * If both press at once, the transport session IDs break the tie. */
enum { DC_REQUEST_TURN=0xf8, DC_GRANT_TURN=0xf9 };

static inline uint8_t dc_wire_keys(DcWire *w,uint8_t keys,int64_t now,
                                   uint8_t confirm,uint8_t cancel)
{
    const bool press=(keys&confirm) && !w->held;
    w->held=(keys&confirm)!=0;
    if(!w->service || w->closing)return keys;
    // During a short turnaround the native pins can vanish for one scan.
    // Keep the granted key level stable until the end of that pulse.
    if(w->idle_since && !(keys&cancel))return (keys&~confirm)|(now<w->pulse_until?confirm:0u);
    if(keys&cancel){
        w->request_until=w->pulse_until=0;
        w->asked=w->grant=false;
        return keys;
    }
    if(now>=w->request_until){w->asked=false;w->request_until=0;}
    if(press && !w->sent && !w->received && !w->driving &&
       now>=w->reserved_until && !w->request_until){
        // Keep one local B edge while the other player navigates to
        // BATTLE. Start the short reply deadline only once the request
        // has actually entered the paired transport. Cancel/exit clears it.
        w->request_until=now+15000000;
    }
    return (keys&~confirm) | (now<w->pulse_until ? confirm : 0u);
}

static inline void dc_wire_input(DcWire *w,DcGuest guest,NestNowView v,int64_t now)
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
    const bool accepted=guest.dv ? dv_contact_write(guest.dv,w->service,bytes)
                                 : dmc_contact_write(guest.dmc,w->service,bytes);
    if(accepted)w->received++;
    else w->rejected++;
    nest_ir_consume(v.rx,sizeof bytes);
}

static inline void dc_wire_close(DcWire *w,int64_t now,bool aborting)
{
    NestNowView v=digimon_now_poll(w->service,false,false,aborting,now);
    w->closing=v.closing;
    if(!v.closing)w->service=0;
}

static inline void dc_wire_poll(DcWire *w,DcGuest guest,DmcPins pins,
                                bool memory_ready,int64_t now)
{
    if(w->closing){dc_wire_close(w,now,false);return;}
    if(!w->service){
        if(!pins.service)return;
        *w=(DcWire){.started=now,.service=pins.service,.held=w->held};
    }
    /* GPCE4 bit-bangs its own data line. Color Evolution needs the
     * timer peripheral to finish a roughly 190 ms turn. Never block the
     * CPU, audio or radio task while the timer runs. */
    if(guest.dv){
        if(!pins.driving)w->release_at=0;
        else if(!w->release_at)w->release_at=now+190000;
        else if(now>=w->release_at){
            pins.driving=false;
            w->release_at=0;
        }
    }
    /* IOB3 stays in output mode for roughly 200 ms, far longer than
     * a 1..5 ms worker slice. Capture the eight native words only on
     * release, including the last turn (which leaves RX disabled). */
    if(w->driving && !pins.driving){
        if(w->pending || !(guest.dv ? dv_contact_read(guest.dv,w->service,w->packet)
                                   : dmc_contact_read(guest.dmc,w->service,w->packet)))w->rejected++;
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
    }else if(pins.ready && now<w->request_until && !w->asked && !w->sent && !w->received){
        const uint8_t tag=DC_REQUEST_TURN;
        w->asked=nest_ir_push(v.tx,&tag,1);
        if(w->asked)w->request_until=now+1500000;
    }
    if(w->pending && nest_ir_push(v.tx,w->packet,DMC_PACKET)){
        w->pending=false;
        w->sent++;
    }
}
