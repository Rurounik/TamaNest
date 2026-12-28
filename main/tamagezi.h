// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define TGZ_HEADER 0xffaa5500u
#define TGZ_FP 0xa53f1a83u
#define TGZ_ROM_BYTES 4194304u
#define TGZ_ROM_CRC 0x157e208fu
#define TGZ_W 160
#define TGZ_H 128
#define TGZ_HZ 8000000
#define TGZ_TICK (TGZ_HZ / 64)
#define TGZ_RELEASE (TGZ_HZ / 10)  /* keep rests and DAC decay for 100 ms */

typedef struct {
    int16_t fifo[16], level, out;
    uint8_t head,count;
    int32_t timer;
} TgzDac;

typedef struct {
    TgzDac dac[2];
    uint8_t key_tick,press;
    int32_t sample_timer;
    uint8_t ram[2048];
    uint16_t pc;
    uint8_t a,x,y,p,sp,irq_bank,in_irq,wait;
    uint8_t tx_bits,tx,reply,input,ee_stage,ee_bits,ee_bit,ee_ptr,ee_byte,eeprom[256];
    uint8_t rtc[8],ticks,pending,keys;
    uint16_t dma[2][2];
    int32_t budget, timer;
    uint8_t cmd, arg, x0,x1,y0,y1,cx,cy,partial,lit;
    uint16_t fb[TGZ_W*TGZ_H];
} TgzState;

/* Transient external pin and timer events. No radio state in checkpoints. */
enum { TGZ_IR_TIMER=1, TGZ_IR_FALL, TGZ_IR_RISE };

typedef struct {
    TgzState s;
    /* These switches only affect execution cost and host PCM.
     * They are outside TgzState so R17 and R18 saves stay compatible. */
    bool fast_video, stream_audio, linear_audio;
    uint8_t ir_irq, ir_low;
    int16_t prior[2];
    int release_cycles;
    const uint8_t *rom[64];
    void (*sample)(int16_t);
    void (*present)(const uint16_t *);
    int fault;
    uint32_t frames;
} Tgz;
void tgz_reset(Tgz *m, const uint8_t *const pages[64]);
bool tgz_state_valid(const TgzState *s);
void tgz_run(Tgz *m, int cycles, uint8_t keys);
/* Apply EN item names to a completed display copy, outside guest state. */
void tgz_present_labels(const Tgz *m, uint16_t *frame);
int64_t tgz_sleep_us(const Tgz *m);
bool tgz_has_pet(const Tgz *m);
/* pixels has room for 64 x 64 native RGB565 pixels. */
bool tgz_pet(const Tgz *m, uint16_t *pixels, uint16_t key, uint8_t *width, uint8_t *height);
