/* Internal keys 1,2,4 are the toy's R79 matrix, not the board buttons.
 * 0x80 denotes an already resolved AMOLED action. On LCD collect chords. */
#pragma once
#include "../classic_game.h"
typedef struct { uint8_t collecting, sent, direct; uint32_t wait_us, pulse_us; } VpKeys;

static inline uint8_t vp_pins(unsigned kind, unsigned k)
{
    static const uint8_t pins[][8]={
        {0,2,4,6,8,10,12,14},   /* Super Gyaoppi, including the history chord */
        {0,2,4,6,8,16,12,14},   /* Big Cat D */
        {0,2,4,6,8,16,12,14},   /* Apollo 2 Rev */
        {0,8,32,40,16,6,48,56}, /* Apollo 8 Mode drives PA1 and PA2 */
        {0,8,32,40,16,4,48,56}, /* Prince & Princess */
        {0,2,16,6,4,1,12,8}     /* Twins left, enter, up, right, esc, down, clock */
    };
    return pins[kind-CLS_GYA][k&7];
}
static inline uint8_t vp_buttons(VpKeys *b,unsigned kind,unsigned mask,uint32_t us)
{
    /* Both Apollo ROMs re-read the pins about 124 ms after the first
     * edge. Extend short taps in toy time, never delay the first edge.
     * A different direct key always wins over an old pulse. */
    bool ap=kind==CLS_PRINCE || kind==CLS_AP8;
    if (mask&0x80 || kind==CLS_GYA || b->direct) {
        uint8_t key=mask&7;
        if (ap && key && key!=b->direct)
            *b=(VpKeys){.direct=key,.pulse_us=136000};
        uint8_t out=key ? key : b->pulse_us ? b->direct : 0;
        if (!ap || b->pulse_us<=us) *b=(VpKeys){.direct=ap ? key : 0};
        else b->pulse_us-=us;
        return vp_pins(kind,out);
    }
    mask&=7;
    if (b->sent) {
        b->pulse_us=b->pulse_us>us ? b->pulse_us-us : 0;
        if (b->pulse_us || (mask && !(mask&~b->sent))) return vp_pins(kind,b->sent);
        *b=(VpKeys){0};
    }
    if (!b->collecting && !mask) return 0;
    b->collecting|=mask;
    b->wait_us+=us;
    if (mask && b->wait_us<22000 && b->collecting!=7) return 0;
    b->sent=b->collecting;
    b->pulse_us=ap ? 136000 : 36000;
    return vp_pins(kind,b->sent);
}
/* Closest edge, no painted overlay. A dead zone keeps taps on the pet
 * from navigating. A diagonal that falls exactly on the divider is vertical. */
static inline uint8_t vp_touch(unsigned kind,int x,int y,int side)
{
    if (x<0 || y<0 || x>=side || y>=side || !cls_vpet(kind)) return 0;
    int dx=2*x+1-side,dy=2*y+1-side;
    int ax=dx<0?-dx:dx, ay=dy<0?-dy:dy;
    if (ax<side/5 && ay<side/5) return 0;
    unsigned dir=ax>ay ? (dx<0?0:1) : (dy<0?2:3);
    /* left, right, up, down. Only Twins has four electrical directions. */
    static const uint8_t key[][4]={
        {4,1,4,1},  /* Gyaoppi: clock/back, next */
        {5,1,5,1},  /* Big Cat: D, A */
        {5,1,5,1},  /* Apollo 2: reverse, mode */
        {1,4,1,4},  /* Apollo 8 */
        {1,4,1,4},  /* Prince */
        {1,4,3,6},  /* Twins */
        {2,1,2,1}   /* Nikko: center, left */
    };
    return key[kind-CLS_GYA][dir];
}
static inline uint8_t vp_action(unsigned kind,uint8_t keys)
{
    if (keys==3) {
        if (kind==CLS_TWINS || kind==CLS_GYA) return 7; /* Clock / History */
        if (kind==CLS_CAT || kind==CLS_AP2) return 5;
    }
    if (keys==1) return kind==CLS_NIKKO ? 4 : 2;
    /* There is only one back/Mode command on these toys. */
    if (keys==2 || keys==4) return kind==CLS_NIKKO ? 2 :
        (kind==CLS_AP8 || kind==CLS_PRINCE || kind==CLS_TWINS) ? 5 : 4;
    return 0;
}

/* AMOLED only. Keep a held C for the Nest menu, then send one native
 * Back on a short release. A press that wakes the screen stays a wake
 * press even if the screen lights up before the key is released. */
typedef struct { int64_t start, until; bool held, wake, chord; } VpBack;
static inline uint8_t vp_game_keys(VpBack *p,uint8_t keys,bool lit,int64_t now,int64_t hold)
{
    if (keys&4) {
        if (!p->held) *p=(VpBack){.start=now,.held=true,.wake=!lit};
        if (keys!=4) p->chord=true;
        return p->wake && !p->chord ? 4 : 0;
    }
    if (p->held) {
        if (!keys && !p->chord && !p->wake && lit && now-p->start<hold)
            p->until=now+96000;
        p->held=false;
    }
    if (keys || !lit) p->until=0;
    return now<p->until ? 4 : keys;
}
typedef struct { uint8_t active; int64_t began; } VpTouch;
static inline uint8_t vp_touch_hold(VpTouch *t,uint8_t k,int64_t now)
{
    /* A very quick tap still reaches the toy's input scan. No chord on slides. */
    if (k && k!=t->active) { t->active=k; t->began=now; }
    if (!k && now-t->began>=32000) t->active=0;
    return t->active;
}
