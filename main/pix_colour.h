// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "pix_cart.h"

// One embedded RGB565 colour chart, both the default image in the camera
// and the swatches on the display. The guest sees the selected patch alone
// so the other colours cannot skew its own ingredient classifier.
enum { PX_SWATCHES=5, PX_BAR_X=60, PX_CELL=72, PX_BAR_H=48 };
static const uint16_t px_colours[PX_SWATCHES]={0xe8e4,0xff80,0x3a59,0xffff,0x0000};
static inline void px_chart(PxCart *c) { px_camera(c,px_colours,PX_SWATCHES,1); }
static inline int px_swatch(int x,int y) {
    return y>=0 && y<PX_BAR_H && x>=PX_BAR_X && x<PX_BAR_X+PX_SWATCHES*PX_CELL
        ? (x-PX_BAR_X)/PX_CELL : -1;
}
typedef struct {
    uint32_t last,base;
    unsigned recent,delay,hold;
    unsigned pressure,settle;
    int selected;
} PxView;
static inline void px_pick(PxCart *cart,PxView *v,int which,bool capture) {
    if(which<0 || which>=PX_SWATCHES)return;
    px_solid(cart,px_colours[which]);
    v->selected=which;
    v->base=(uint32_t)pix_stat(PIX_STAT_CAMERA_FRAMES);
    v->settle=96;
    pix_camera_fps(4);
    v->delay=capture?68:0;
    v->hold=0;
}
// The virtual sensor is a still image. When the CPU falls behind,
// request fewer duplicate exposures. Neither the guest clock nor the
// graphics rate depends on this. Restore full sampling for any input.
static inline unsigned px_sensor_rate(PxView *v,unsigned keys,bool late) {
    if(!v->recent) {
        v->pressure=v->settle=0;
        return 4;
    }
    if(late){
        if(!v->pressure && v->recent<=46)v->recent+=18;
        v->pressure=150;
    }
    else if(v->pressure)v->pressure--;
    if(keys || v->delay || v->hold)v->settle=96;
    else if(v->settle)v->settle--;
    return v->pressure && !v->settle ? 2 : 4;
}
// The game photographs its camera preview. Wait for the new pixels to
// traverse sensor, scaler and panel before sending a single shutter edge.
// Measure this in guest frames so a slow SD card cannot shorten the delay.
static inline unsigned px_view_step(PxView *v) {
    uint32_t n=(uint32_t)pix_stat(PIX_STAT_CAMERA_FRAMES);
    if (pix_power() && n && n!=v->last) v->recent=v->pressure ? 64 : 46;
    else if(v->recent)v->recent--;
    v->last=n;
    if (!pix_power() || !v->recent) {
        v->recent=v->delay=v->hold=0;
        return 0;
    }
    if (v->delay && --v->delay==0) {
        if(n-v->base>=2)v->hold=12;
        else v->delay=1; // still finishing a slow exposure
    }
    if (v->hold) { v->hold--; return PIX_SHUTTER; }
    return 0;
}
