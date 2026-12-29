#pragma once
#ifdef ESP_PLATFORM
#include "sdkconfig.h"
#endif
#include "../classic_game.h"
typedef struct { uint8_t collecting, sent, resolved; uint32_t wait_us, pulse_us; } VpKeys;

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
/* The two three-key layouts use their native physical order. The other
 * five use A next, B enter and C back, plus their original touch inputs.
 * Low bits here denote physical buttons. Convert once, after collecting a
 * chord, so a real A+C cannot accidentally become two navigation steps. */
static inline bool vp_touch_enabled(unsigned kind)
{
    return cls_vpet(kind) && kind!=CLS_GYA && kind!=CLS_NIKKO;
}
static inline uint8_t vp_action(unsigned kind,unsigned keys)
{
    keys&=7;
    if (kind==CLS_GYA || kind==CLS_NIKKO) return keys;
    if (kind==CLS_CAT || kind==CLS_AP2) {
        if (keys==3 || keys==5) return 5; /* D / Rev */
        return keys<=4 ? keys : 0;
    }
    if (keys==1) return 4; /* right */
    if (keys==2) return 2; /* enter */
    if (keys==4) return 5; /* Mode / Esc */
    if (keys==5) return 1; /* left */
    if (kind==CLS_TWINS) {
#if !CONFIG_TAMANEST_BOARD_LCD154
        if (keys==3) return 7; /* retain AMOLED clock shortcut */
#endif
        if (keys==3 || keys==6 || keys==7) return keys; /* up, down, clock */
    }
    return 0;
}

/* Bit 7 marks an already resolved touch direction. Physical and touch
 * presses share the debounce pulse but never combine into a chord. */
static inline uint8_t vp_buttons(VpKeys *b,unsigned kind,unsigned mask,uint32_t us)
{
    unsigned hold=(kind==CLS_PRINCE || kind==CLS_AP8) ? 136000 :
                  (kind==CLS_CAT || kind==CLS_GYA) ? 72000 : 36000;
    if (!(mask&7)) mask=0;
    if (b->sent) {
        bool same=mask==b->sent ||
            (mask && !(b->sent&0x80) && !(mask&~b->sent));
        /* On menu-only touch layouts, a stationary finger is one step.
         * Release its electrical line after the minimum scan pulse so
         * Enter can be read even with the finger resting on the glass.
         * Twins also needs sustained directions while moving. */
        if (same && (mask&0x80) && kind!=CLS_TWINS && !b->pulse_us) return 0;
        if (same || (!mask && b->pulse_us)) {
            b->pulse_us=b->pulse_us>us ? b->pulse_us-us : 0;
            return vp_pins(kind,b->resolved);
        }
        *b=(VpKeys){0};
    }
    if (!mask && !b->collecting) return 0;
    if (mask&0x80) {
        b->sent=mask;
        b->resolved=mask&7;
    } else {
        b->collecting|=mask;
        b->wait_us+=us;
        if (kind!=CLS_GYA && mask && b->wait_us<22000 && b->collecting!=7) return 0;
        b->sent=b->collecting;
        b->resolved=vp_action(kind,b->sent);
    }
    b->pulse_us=hold>us ? hold-us : 0;
    return vp_pins(kind,b->resolved);
}
/* Apollo 8 and Prince recheck the direction and finish drawing before
 * accepting Enter. Keep one quick B until the CPU next waits for input.
 * Do not queue other commands or carry a tap into a long animation. */
typedef struct { VpKeys keys; uint32_t follow_us; bool confirm; } VpScan;
static inline uint8_t vp_scan(VpScan *s,unsigned kind,unsigned mask,uint32_t us,bool idle)
{
    VpKeys *b=&s->keys;
    if (kind!=CLS_AP8 && kind!=CLS_PRINCE) return vp_buttons(b,kind,mask,us);
    if (s->follow_us) {
        if (mask && mask!=2 && (s->confirm || mask!=b->sent)) {
            s->follow_us=0;
        } else if (idle && !b->pulse_us) {
            if (s->confirm) mask=2;
            s->follow_us=0;
        } else if (s->follow_us<=us) {
            s->follow_us=0;
        } else {
            if (mask==2) { s->confirm=true; mask=0; }
            s->follow_us-=us;
        }
        if (!s->follow_us) s->confirm=false;
    }
    uint8_t previous=b->sent;
    uint8_t pins=vp_buttons(b,kind,mask,us);
    if (idle && b->sent!=previous && (b->resolved==1 || b->resolved==4)) s->follow_us=550000;
    return pins;
}
/* Closest edge, no painted overlay. A dead zone keeps taps on the pet
 * from navigating. A diagonal that falls exactly on the divider is vertical. */
static inline uint8_t vp_touch(unsigned kind,int x,int y,int side)
{
    if (x<0 || y<0 || x>=side || y>=side || !vp_touch_enabled(kind)) return 0;
    int dx=2*x+1-side,dy=2*y+1-side;
    int ax=dx<0?-dx:dx, ay=dy<0?-dy:dy;
    if (ax<side/5 && ay<side/5) return 0;
    unsigned dir=ax>ay ? (dx<0?0:1) : (dy<0?2:3);
    /* left, right, up, down. Only Twins has four electrical directions. */
    static const uint8_t key[][4]={
        {0},        /* Gyaoppi: physical only */
        {5,1,5,1},  /* Big Cat: D, A */
        {5,1,5,1},  /* Apollo 2: reverse, mode */
        {1,4,1,4},  /* Apollo 8 */
        {1,4,1,4},  /* Prince */
        {1,4,3,6},  /* Twins */
        {0}         /* Nikko: physical only */
    };
    return key[kind-CLS_GYA][dir];
}
/* C alone is deferred to release. A chord containing C is a game
 * command even when its keys are released in different orders. */
typedef struct { int64_t start, until; bool held, wake; uint8_t chord; } VpBack;
static inline uint8_t vp_game_keys(VpBack *p,uint8_t keys,bool lit,int64_t now,int64_t hold)
{
    if (p->chord) {
        if (!keys) *p=(VpBack){0};
        else p->chord|=keys;
        return p->chord;
    }
    if ((keys&4) && keys!=4) {
        *p=(VpBack){.chord=keys};
        return keys;
    }
    if (keys==4) {
        if (!p->held) *p=(VpBack){.start=now,.held=true,.wake=!lit};
        return p->wake ? 4 : 0;
    }
    if (p->held) {
        if (!keys && !p->wake && lit && now-p->start<hold) p->until=now+96000;
        p->held=false;
    }
    if (keys || !lit) p->until=0;
    return now<p->until ? 4 : keys;
}
typedef struct { uint8_t active; bool blocked; int64_t began; } VpTouch;
static inline uint8_t vp_touch_hold(VpTouch *t,uint8_t k,int64_t now)
{
    /* A very quick tap still reaches the toy's input scan. No chord on slides. */
    if (k && k!=t->active) { t->active=k; t->began=now; }
    if (!k && now-t->began>=32000) t->active=0;
    return t->active;
}

/* A finger resting on a direction must not reselect it when B comes up. */
static inline uint8_t vp_touch_sample(VpTouch *t,unsigned kind,bool down,int x,int y,
                                      int side,bool buttons,int64_t now)
{
    if (buttons || t->blocked) {
        *t=(VpTouch){.blocked=down};
        return 0;
    }
    return vp_touch_hold(t,down ? vp_touch(kind,x,y,side) : 0,now);
}
