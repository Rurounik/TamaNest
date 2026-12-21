// SPDX-License-Identifier: GPL-3.0-or-later
// Two independent instances of the real worker and the same contact
// bridge as the firmware. Only task scheduling and SDK calls are mocked.
#include "mix_worker.c"
#include "dmc_link.h"
static DcWire wire;
unsigned port_keys(unsigned raw,int64_t us){
    if(!starts)session=800+SIDE*617;
    return dc_wire_keys(&wire,(uint8_t)raw,us);
}
unsigned port_tick(Dmc *d,int64_t us,bool ready){
    const DmcPins pins=dmc_pins(d);
    dc_wire_poll(&wire,d,pins,ready,us);
    assert(!wire.failed);
    return wire.sent | (wire.received<<8) | (wire.rejected<<16) | ((unsigned)wire.service<<24);
}
