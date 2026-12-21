// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdbool.h>
#include <stdint.h>

/* Condition only the two native debug screens. A staggered press must
 * not select the next status page before the guest sees all three keys.
 * The cartridge debouncer needs a short key-up interval between chords.
 * No synthetic second press: B+C must actually be held or pressed again. */
typedef struct {
    int64_t first, until, gap;
    uint8_t pending, down;
    bool wait_up;
} DcChords;
static inline uint8_t dc_chord_keys(DcChords *c, bool allowed, uint8_t keys, int64_t now)
{
    if(!keys && !c->down && !c->pending && !c->gap && !c->wait_up)return 0;
    if(c->wait_up){
        if(!keys)c->wait_up=false;
        return 0;
    }
    if(c->down==7 || c->down==6){
        if(now<c->until || keys==c->down)return c->down;
        if(c->down==7){
            c->gap=now+80000;
        }else c->wait_up=keys!=0;
        c->down=0;
        return 0;
    }
    if(c->gap){
        if(now<c->gap)return 0;
        c->gap=0;
        if(keys && keys!=6 && keys!=7){c->wait_up=true;return 0;}
    }
    if(!allowed){c->first=0;c->pending=c->down=0;return keys;}
    if(keys==7 || (keys==6 && c->pending && now-c->first>=35000)){
        c->first=0;
        c->pending=0;
        c->down=keys;
        c->until=now+100000;
        return keys;
    }
    if(c->down){
        if(now<c->until)return c->down;
        if(!keys)c->down=0;
        return keys;
    }
    if(!c->pending && (!keys || keys==4))return keys;
    if(!c->pending)c->first=now;
    if(keys)c->pending=keys;
    if(now-c->first<35000 && keys)return 0;
    c->down=c->pending;
    c->until=now+85000; // more than four 60 Hz scans even on a quick tap
    c->pending=0;
    c->first=0;
    return c->down;
}
