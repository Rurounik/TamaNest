// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "pix_machine.h"

// Physical keys. Reserve C alone for the host until released. Keep the
// real three-pad press for the game's care actions. Times in microseconds.
typedef struct {
    int64_t since,until,touch_until;
    unsigned first,latch,pulse,zone;
    int64_t chord_since;
    bool consumed,menu,shutter,camera;
} PxKeys;
static inline unsigned px_keys(PxKeys *k, unsigned raw, unsigned touch, int64_t now, int hold_ms) {
    if (touch && touch!=k->zone) {
        k->zone=touch;
        k->touch_until=now+40000;
    } else if (!touch && now>=k->touch_until) k->zone=0;
    if (!raw) {
        if (k->shutter && !k->latch) {
            k->pulse=PIX_SHUTTER;
            k->until=now+105000;
        } else if (k->first && !k->consumed && !k->latch) {
            k->pulse=k->first;
            // A short tap still gets at least three complete guest ticks
            // from the input queue. Do not add another 90 ms at release.
            k->until=now;
            k->first=0;
            return k->zone | k->pulse;
        }
        k->first=k->latch=0;
        k->consumed=k->menu=k->shutter=false;
        return k->zone | (now<k->until?k->pulse:0);
    }
    if (!k->first) {
        k->first=raw;
        k->since=now;
        k->until=0;
    }
    if (raw==7) k->latch=7;
    else if (!k->latch && (raw==3 || k->shutter)) {
        if (!k->shutter) { k->chord_since=now; k->shutter=true; }
        // Let the third contact settle before firing the camera.
        if (now-k->chord_since<35000) return 0;
        k->latch=PIX_SHUTTER;
    }
    else if ((raw&4) && raw!=4 && !k->latch) k->latch=raw;
    if (k->latch) {
        if(!k->consumed || k->pulse!=k->latch) {
            k->pulse=k->latch;
            k->until=now+95000;
        }
        k->consumed=true;
        return k->latch;
    }
    if (raw==4 && k->first==4) {
        if(now-k->since>=hold_ms*1000LL) k->menu=k->consumed=true;
        return k->zone;
    }
    // After hardware debounce allow a second contact to settle. Keep
    // the larger chord window during live camera use (A+B shutter).
    if(now-k->since<(k->camera?35000:16000))return k->zone;
    if(!k->consumed) { k->until=now+40000;k->pulse=raw; }
    k->consumed=true;
    return k->zone|raw;
}
// Use the complete rotated panel. When a finger crosses two boundaries
// between touch reports, queue the middle pad too. The firmware queue
// stretches each transition to at least three 75 Hz guest frames.
static inline unsigned px_zone(int x, int width) {
    return x<width/3 ? PIX_BUTTON_A : x<2*width/3 ? PIX_BUTTON_B : PIX_BUTTON_C;
}
static inline bool px_crossed(unsigned from, unsigned to) {
    return (from==PIX_BUTTON_A && to==PIX_BUTTON_C) ||
           (from==PIX_BUTTON_C && to==PIX_BUTTON_A);
}
// A menu gesture runs for a fixed number of guest frames, independent of
// display load. One pad at a time, just as for a moving finger.
enum { PX_LEFT=9, PX_RIGHT=10 };
static inline unsigned px_gesture(unsigned action, unsigned frame) {
    if (action==PIX_SHUTTER) return frame<10?PIX_SHUTTER:0;
    if (frame>=15 || (action!=PX_LEFT && action!=PX_RIGHT)) return 0;
    unsigned zone=frame/5;
    return 1u << (action==PX_LEFT ? 2-zone : zone);
}

// Local queue metadata, stripped before the Sonix port. A moving
// finger, even if it rests on A, must never be turned into extra taps.
enum { PX_TOUCH_PAD=16, PX_NAV_NONE=0, PX_NAV_LETTERS=1, PX_NAV_ICONS=2,
       PX_NAV_ROOM=3, PX_NAV_CANCEL=4, PX_NAV_FIRST=39, PX_NAV_PERIOD=24, PX_NAV_WIDTH=4 };
typedef struct {
    unsigned last,kind,age,burst;
} PxNav;
// Both ROMs sample each pad every three guest ticks. A long hold in the
// letter strip or the icon grid is not a sequence of taps. Convert only
// physical A there. Changes of screen cancel repetition until release.
static inline unsigned px_nav_key(PxNav *p,unsigned pad,unsigned kind) {
    unsigned keys=pad&15u;
    if(!pad) {
        p->last=p->kind=p->age=0;
        return 0;
    }
    if(pad!=p->last) {
        bool fresh=!p->last;
        p->last=pad;
        p->kind=p->age=p->burst=0;
        if(fresh && kind && (pad==PIX_BUTTON_A || (kind!=PX_NAV_ROOM &&
                            (pad==PIX_BUTTON_B || pad==PIX_BUTTON_C)))) {
            p->burst=18;
            if(pad==PIX_BUTTON_A && kind!=PX_NAV_ROOM)p->kind=kind;
        }
    }
    if(!p->kind)return keys;
    if(kind!=p->kind) {p->kind=PX_NAV_CANCEL;p->burst=0;return 0;}
    if(p->age==PX_NAV_FIRST+PX_NAV_PERIOD)p->age=PX_NAV_FIRST;
    unsigned age=p->age++;
    if(age==PX_NAV_FIRST)p->burst=18;
    return (age<PX_NAV_WIDTH || (age>=PX_NAV_FIRST && age<PX_NAV_FIRST+PX_NAV_WIDTH))
           ? PIX_BUTTON_A : 0;
}
