/* Physical A/B/C and capacitive input for the extra Classic pets.
 * Keys 1..7 are chords. Touch emits the same masks without a chord delay.
 * No debounce on the original three-button Gyaoppi or Nikko matrix. */
#pragma once
#include "../classic_game.h"
typedef struct { uint8_t collecting, sent; uint32_t wait_us, pulse_us; } VpKeys;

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
    if (mask&0x80 || kind==CLS_GYA) {
        *b=(VpKeys){0};
        return vp_pins(kind,mask);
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
    if (mask && b->wait_us<36000 && b->collecting!=7) return 0;
    b->sent=b->collecting;
    b->pulse_us=52000;
    return vp_pins(kind,b->sent);
}
static inline uint8_t vp_touch(unsigned kind,int x,int y,int side)
{
    if (x<0 || y<0 || x>=side || y>=side) return 0;
    if (kind==CLS_TWINS) {
        if (y<side/3) return x<side/3 ? 5 : x>=2*side/3 ? 7 : 3;
        if (y>=2*side/3) return 6;
    } else if (kind!=CLS_GYA && kind!=CLS_NIKKO && y<side/3) return 5;
    return 1u<<((3*x)/side);
}
