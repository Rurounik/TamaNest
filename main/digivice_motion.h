// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>
#include "digivice.h"

// One g is 8192 on the QMI8658. Ignore still batches, including the first
// static gravity vector after boot. Look at magnitude, independent of
// board orientation. The ROM gets the unmodified XYZ series, never an
// artificial step count. Keep a trailing batch so its filter can settle.
static inline bool dv_moving(const int16_t xyz[DV_FIFO][3],bool *tail) {
    uint32_t low=UINT32_MAX,high=0;
    for(int i=0;i<DV_FIFO;i++) {
        int32_t x=xyz[i][0],y=xyz[i][1],z=xyz[i][2];
        uint32_t mag=(uint32_t)(x*x)+(uint32_t)(y*y)+(uint32_t)(z*z);
        if(mag<low)low=mag;
        if(mag>high)high=mag;
    }
    bool moving=high-low>(8192u*8192u)/8u;
    bool send=moving || *tail;
    *tail=moving;
    return send;
}
