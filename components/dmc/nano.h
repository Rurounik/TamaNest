// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "dmc.h"
// Effective unSP cycle budget calibrated to Blue Lock on the original
// handheld. Includes its memory and display wait times, not a PLL reading.
#define NANO_EXEC_HZ 47500000
#ifdef __cplusplus
extern "C" {
#endif

enum { NANO_SIDE=128, NANO_BYTES=0x800000, NANO_HEADER=0x58335047, NANO_BL_FP=0x165313d2 };
#define NANO_SAVE ".nano.sav"
typedef struct Nano Nano;
static inline bool nano_header(uint32_t word, size_t bytes) {
    return word==NANO_HEADER && bytes==NANO_BYTES;
}
// Blue Lock GPCE200A. The programme and vectors are in the SPI image.
Nano *nano_open(const char *path,const char **error,void *(*allocate)(size_t),void (*release)(void *));
void nano_close(Nano *n);
void nano_reset(Nano *n); // retains the cartridge's writable sectors
// Bits 0/1/2 are the three buttons. 'origin' timestamps the start of this
// quantum in nanoseconds. No dependency on the host's date or time zone.
bool nano_step(Nano *n,uint32_t us,unsigned keys,uint64_t origin,DmcToneSink emit);
// Overdue awake time only. Service the RTC and buzzer without racing
// through overdue poses. Never substitute this for the standby replay.
bool nano_wait(Nano *n,uint32_t us,uint64_t origin,DmcToneSink emit);
// Worker only. A queued edge is consumed by an actual GPIO scan.
uint32_t nano_scans(const Nano *n);
bool nano_training(const Nano *n);
// Worker only. Zero outside weights, one while closed, 2..11 for the
// ten A windows. A new window never inherits a tap from the previous one.
enum { NANO_LIFT_CLOSED=1 };
unsigned nano_lift_cue(const Nano *n);
// Optional half-open comparison bounds, one pair per 128-pixel row.
bool nano_bounds(const Nano *n,uint8_t *left,uint8_t *right);
// Only fully on-screen ball positions. The ROM selects the reload.
typedef struct { uint8_t path,index,ticks; } NanoBall;
NanoBall nano_ball(const Nano *n);
bool nano_asleep(const Nano *n);
bool nano_powered_off(const Nano *n);
uint32_t nano_sleep_us(const Nano *n);
uint32_t nano_pwm_us(const Nano *n);
bool nano_ready(const Nano *n);
const uint16_t *nano_pixels(const Nano *n);
void nano_posted(Nano *n);
uint32_t nano_pc(const Nano *n);
bool nano_save(Nano *n,const char *path);
bool nano_load(Nano *n,const char *path);
#ifdef __cplusplus
}
#endif
