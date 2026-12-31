// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "t18_nest_stream.h"

enum { ON_CAP=4096, ON_ERROR=-1, ON_MORE, ON_READ, ON_WRITE, ON_DONE };
typedef struct {
    nest_ir_ring tx,rx;
    uint8_t txbuf[ON_CAP+4],rxbuf[ON_CAP],adjusted[1100];
    uint8_t in[ON_CAP+1],out[ON_CAP],expected[16];
    unsigned pos,nin,nout,check,ms,idle,delay,frames;
    unsigned age_ms,press_ms;
    // Optional S1C33 guest. The T18 adapter stays detached for M!X.
    bool (*mix_tick)(uint8_t keys);
    char activity;
    uint8_t address;
    bool shift,host,wait,disc,final,started,active;
    int result;
} T18Wifi;
bool t18link_wifi_ready(void);
unsigned t18link_wifi_age(void);
bool t18_wifi_begin(T18Wifi *w,bool host);
void t18_wifi_step(void *context);
void t18_wifi_end(T18Wifi *w,bool keep);
