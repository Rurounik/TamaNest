// SPDX-License-Identifier: GPL-3.0-or-later
/* TamaNest - Pocket Pikachu Color / Pokemon Pikachu 2. Stand-alone SM83
 * interpreter and peripherals for the 48 KiB unit. This is a flat mask ROM,
 * with its own IRQ controller, timers and LCD (no GB BIOS or cartridge).
 * The small set of peripheral divisors and LCD colors are estimates. */
#ifndef TN_PIKACHU2_H
#define TN_PIKACHU2_H

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#define PK2_ROM_SIZE 49152u
#define PK2_ROM_CRC 0x53bdc5cau
#define PK2_HZ 4194304u
#define PK2_MC (PK2_HZ / 4u)
#define PK2_MAGIC 0x01324b50u
enum { PK2_Z = 128, PK2_N = 64, PK2_H = 32, PK2_C = 16 };
enum { PK2_FRAME = 1, PK2_PAD = 2, PK2_TIMER = 4, PK2_STEP = 8,
       PK2_SOUND = 32, PK2_ADC = 64, PK2_RTC = 128 };

typedef struct {
    uint32_t magic, fraction, second, timer[2], sound, adc;
    uint16_t pc, sp, step_us;
    uint8_t steps_due;
    uint8_t r[8];                      /* B C D E H L F A, F occupies (HL)'s slot */
    uint8_t ime, delay, stopped, fault, debt;
    uint8_t ram[0x600];                /* work RAM incl. stack, then 32 LCD rows */
    uint8_t io[0x100];
    uint8_t lcd[32][10];               /* last completed scan, incl. segments */
    uint8_t contrast, on;
} pk2_state;

typedef struct {
    pk2_state s;
    const uint8_t *rom;
    uint32_t key_reads;
    uint8_t keys, step, dirty, lcd_written;
} pk2_core;

static inline uint16_t pk2_pair(const pk2_state *s, unsigned i)
{
    return i == 3 ? s->sp : (uint16_t)((s->r[i*2] << 8) | s->r[i*2+1]);
}
static inline void pk2_set_pair(pk2_state *s, unsigned i, uint16_t v)
{
    if (i == 3) s->sp = v;
    else { s->r[i*2] = v >> 8; s->r[i*2+1] = (uint8_t)v; }
}

/* The timer channels have separate initial count and reload registers.
 * F1/F4 bit 6 starts them. The ROM switches the second vector in RAM
 * between step debounce, timed sound effects and the IR polling loop. */
static inline unsigned pk2_div(unsigned mode)
{
    static const uint16_t div[8] = { 8, 16, 32, 64, 128, 256, 1024, 1024 };
    return div[mode & 7];
}
static inline void pk2_step_pin(pk2_core *c)
{
    if (c->s.io[0xe8] & (c->step ? 1u : 2u)) c->s.io[0xfe] |= PK2_STEP;
}
static inline void pk2_input(pk2_core *c, uint8_t keys, bool step)
{
    if ((keys & ~c->keys) & c->s.io[0xe3]) c->s.io[0xfe] |= PK2_PAD;
    c->keys = keys;
    if (c->step != step) { c->step = step; pk2_step_pin(c); }
}
static inline uint8_t pk2_read(pk2_core *c, uint16_t a)
{
    if (a < 0xc000) return c->rom[a];
    if (a < 0xc600) return c->s.ram[a - 0xc000];
    if (a < 0xff00) return 0xff;
    pk2_state *s = &c->s;
    switch ((uint8_t)a) {
    case 0xdf: /* comparator trip centers the LCD bias DAC */
        return (s->io[0xdf] & 31) < 20 ? 0x20 : 0;
    case 0xe0:
        /* Only count active scans. A wake IRQ also samples the port. */
        if (!s->io[0xe3] && (s->io[0xf1] & 64)) c->key_reads++;
        return (uint8_t)~c->keys;
    case 0xe5: return (uint8_t)((s->io[0xe5] & ~1u) | !c->step);
    case 0xe9: return s->io[0xe9] | 8u;     /* receiver idle, no IR peer */
    case 0xf6: return (uint8_t)((PK2_MC - s->second) >> 12);  /* subsecond divider */
    case 0xf0: case 0xf3: {
        unsigned i = a == 0xfff3;
        if (!s->timer[i]) break;
        return (uint8_t)(255u - (s->timer[i] - 1) / pk2_div(s->io[0xf1+3*i]));
    }
    }
    return s->io[(uint8_t)a];
}
static inline void pk2_write(pk2_core *c, uint16_t a, uint8_t v)
{
    pk2_state *s = &c->s;
    if (a < 0xc000) return;
    if (a < 0xc600) {
        if (a >= 0xc400 && s->ram[a - 0xc000] != v) c->lcd_written = 1;
        s->ram[a - 0xc000] = v;
        return;
    }
    if (a < 0xff00) return;
    unsigned reg = (uint8_t)a;
    s->io[reg] = v;
    switch (reg) {
    case 0xe8: pk2_step_pin(c); break;
    case 0xee: case 0xef: c->lcd_written = 1; break;
    case 0xf1: case 0xf4:
        s->timer[reg == 0xf4] = (v & 0x40) ? (256u - s->io[reg-1]) * pk2_div(v) : 0;
        break;
    case 0xf8:
        s->sound = (v & 64) ? PK2_MC / 32 : 0;
        break;
    case 0xf9:
        /* Two reference samples for the ROM's battery/contrast compensation. */
        s->io[0xfa] = v == 6 ? 0xdc : 0;
        s->io[0xfb] = v == 6 ? 0 : 1;
        s->adc = v ? PK2_MC / 1024 : 0;
        break;
    }
}

static inline uint8_t pk2_next(pk2_core *c) { return pk2_read(c, c->s.pc++); }
static inline uint16_t pk2_word(pk2_core *c)
{
    unsigned l = pk2_next(c);
    return (uint16_t)(l | pk2_next(c) << 8);
}
static inline void pk2_push(pk2_core *c, unsigned v)
{
    pk2_write(c, --c->s.sp, v >> 8);
    pk2_write(c, --c->s.sp, (uint8_t)v);
}
static inline uint16_t pk2_pop(pk2_core *c)
{
    unsigned l = pk2_read(c, c->s.sp++);
    return (uint16_t)(l | pk2_read(c, c->s.sp++) << 8);
}
static inline uint8_t pk2_get(pk2_core *c, unsigned i)
{
    return i == 6 ? pk2_read(c, pk2_pair(&c->s, 2)) : c->s.r[i];
}
static inline void pk2_put(pk2_core *c, unsigned i, uint8_t v)
{
    if (i == 6) pk2_write(c, pk2_pair(&c->s, 2), v);
    else c->s.r[i] = v;
}
static inline bool pk2_cond(uint8_t f, unsigned i)
{
    return !!(f & (i & 2 ? PK2_C : PK2_Z)) == (i & 1);
}
static inline unsigned pk2_z(uint8_t v) { return v ? 0 : PK2_Z; }
static inline void pk2_alu(pk2_state *s, unsigned op, unsigned v)
{
    unsigned a = s->r[7], old_c = (s->r[6] >> 4) & 1u, r, f = 0;
    switch (op) {
    case 0: case 1:
        r = a + v + (op == 1 ? old_c : 0);
        if (r > 255) f = PK2_C;
        if ((a ^ v ^ r) & 16) f |= PK2_H;
        break;
    case 2: case 3: case 7:
        r = a - v - (op == 3 ? old_c : 0);
        f = PK2_N | (r > 255 ? PK2_C : 0);
        if ((a ^ v ^ r) & 16) f |= PK2_H;
        break;
    case 4: r = a & v; f = PK2_H; break;
    case 5: r = a ^ v; break;
    default: r = a | v; break;
    }
    s->r[6] = (uint8_t)(f | pk2_z(r));
    if (op != 7) s->r[7] = (uint8_t)r;
}
static inline uint8_t pk2_rot(pk2_state *s, unsigned y, uint8_t n)
{
    unsigned carry = (s->r[6] >> 4) & 1u, out = 0;
    switch (y) {
    case 0: out = n >> 7; n = (n << 1) | out; break;
    case 1: out = n & 1; n = (n >> 1) | (out << 7); break;
    case 2: out = n >> 7; n = (n << 1) | carry; break;
    case 3: out = n & 1; n = (n >> 1) | (carry << 7); break;
    case 4: out = n >> 7; n <<= 1; break;
    case 5: out = n & 1; n = (n >> 1) | (n & 128); break;
    case 6: n = (n >> 4) | (n << 4); break;
    case 7: out = n & 1; n >>= 1; break;
    }
    s->r[6] = pk2_z(n) | (out << 4);
    return n;
}
static inline unsigned pk2_cb(pk2_core *c)
{
    unsigned op = pk2_next(c), i = op & 7, bit = (op >> 3) & 7;
    uint8_t v = pk2_get(c, i);
    switch (op >> 6) {
    case 0: pk2_put(c, i, pk2_rot(&c->s, bit, v)); break;
    case 1: c->s.r[6] = (c->s.r[6] & PK2_C) | PK2_H | pk2_z(v & (1u << bit));
            return i == 6 ? 3 : 2;
    case 2: pk2_put(c, i, v & ~(1u << bit)); break;
    case 3: pk2_put(c, i, v | (1u << bit)); break;
    }
    return i == 6 ? 4 : 2;
}

/* Return machine cycles. Arithmetic and stack pushes wrap at register width. */
static unsigned pk2_instruction(pk2_core *c)
{
    pk2_state *s = &c->s;
    uint8_t *a = &s->r[7], *f = &s->r[6];
    unsigned op = pk2_next(c), y = (op >> 3) & 7, z = op & 7, p = y >> 1, q = y & 1;
    uint16_t w;
    uint8_t v;
    if (op < 0x40) {
        switch (z) {
        case 0:
            if (y == 0) return 1;
            if (y == 1) {
                w = pk2_word(c);
                pk2_write(c, w, (uint8_t)s->sp);
                pk2_write(c, w+1, s->sp >> 8);
                return 5;
            }
            if (y == 2) { s->pc++; s->stopped = 1; return 1; }
            v = pk2_next(c);
            if (y != 3 && !pk2_cond(*f, y)) return 2;
            s->pc += (int8_t)v;
            return 3;
        case 1:
            if (!q) { pk2_set_pair(s, p, pk2_word(c)); return 3; }
            else {
                unsigned h = pk2_pair(s, 2), b = pk2_pair(s, p), t = h + b;
                *f = (*f & PK2_Z) | (((h ^ b ^ t) & 4096) ? PK2_H : 0) | (t > 65535 ? PK2_C : 0);
                pk2_set_pair(s, 2, (uint16_t)t);
                return 2;
            }
        case 2:
            w = pk2_pair(s, p == 3 ? 2 : p);
            if (q) *a = pk2_read(c, w);
            else pk2_write(c, w, *a);
            if (p >= 2) pk2_set_pair(s, 2, p == 2 ? w + 1 : w - 1);
            return 2;
        case 3: pk2_set_pair(s, p, pk2_pair(s, p) + (q ? -1 : 1)); return 2;
        case 4: case 5:
            v = pk2_get(c, y) + (z == 4 ? 1 : -1);
            *f = (*f & PK2_C) | pk2_z(v) | (z == 5 ? PK2_N : 0) |
                 ((v & 15) == (z == 4 ? 0 : 15) ? PK2_H : 0);
            pk2_put(c, y, v);
            return y == 6 ? 3 : 1;
        case 6: pk2_put(c, y, pk2_next(c)); return y == 6 ? 3 : 2;
        default:
            if (y < 4) { *a = pk2_rot(s, y, *a); *f &= PK2_C; }
            else if (y == 4) {                     /* DAA, including BCD time and steps */
                unsigned cor = 0;
                if ((*f & PK2_H) || (!(*f & PK2_N) && (*a & 15) > 9)) cor |= 6;
                if ((*f & PK2_C) || (!(*f & PK2_N) && *a > 0x99)) cor |= 0x60;
                *a = (*f & PK2_N) ? *a - cor : *a + cor;
                *f = (*f & PK2_N) | pk2_z(*a) | (cor >= 0x60 ? PK2_C : 0);
            } else if (y == 5) { *a ^= 255; *f |= PK2_N | PK2_H; }
            else if (y == 6) *f = (*f & PK2_Z) | PK2_C;
            else *f = (*f & PK2_Z) | ((*f ^ PK2_C) & PK2_C);
            return 1;
        }
    }
    if (op < 0x80) {
        if (op == 0x76) { s->stopped = 2; return 1; }
        pk2_put(c, y, pk2_get(c, z));
        return z == 6 || y == 6 ? 2 : 1;
    }
    if (op < 0xc0) { pk2_alu(s, y, pk2_get(c, z)); return z == 6 ? 2 : 1; }
    switch (z) {
    case 0:
        if (y < 4) {
            if (!pk2_cond(*f, y)) return 2;
            s->pc = pk2_pop(c); return 5;
        }
        v = pk2_next(c);
        if (y == 4) { pk2_write(c, 0xff00u | v, *a); return 3; }
        if (y == 6) { *a = pk2_read(c, 0xff00u | v); return 3; }
        *f = (((s->sp & 15) + (v & 15)) > 15 ? PK2_H : 0) |
             (((s->sp & 255) + v) > 255 ? PK2_C : 0);
        w = s->sp + (int8_t)v;
        if (y == 5) { s->sp = w; return 4; }
        pk2_set_pair(s, 2, w);
        return 3;
    case 1:
        if (!q) {
            w = pk2_pop(c);
            if (p == 3) { *f = w & 0xf0; *a = w >> 8; }
            else pk2_set_pair(s, p, w);
            return 3;
        }
        if (p < 2) {
            s->pc = pk2_pop(c);
            if (p) { s->ime = 1; s->delay = 0; }
            return 4;
        }
        if (p == 2) { s->pc = pk2_pair(s, 2); return 1; }
        s->sp = pk2_pair(s, 2);
        return 2;
    case 2:
        if (y < 4) {
            w = pk2_word(c);
            if (!pk2_cond(*f, y)) return 3;
            s->pc = w; return 4;
        }
        w = q ? pk2_word(c) : 0xff00u | s->r[1];
        if (y >= 6) *a = pk2_read(c, w);
        else pk2_write(c, w, *a);
        return q ? 4 : 2;
    case 3:
        if (!y) { s->pc = pk2_word(c); return 4; }
        if (y == 1) return pk2_cb(c);
        if (y == 6) { s->ime = s->delay = 0; return 1; }
        if (y == 7) { s->delay = 2; return 1; }
        break;
    case 4:
        if (y >= 4) break;
        if (!pk2_cond(*f, y)) { s->pc += 2; return 3; }
        /* fall through */
    case 5:
        if (z == 5 && !q) {
            pk2_push(c, p == 3 ? (*a << 8) | *f : pk2_pair(s, p));
            return 4;
        }
        if (z == 5 && y != 1) break;
        w = pk2_word(c);
        pk2_push(c, s->pc);
        s->pc = w;
        return 6;
    case 6: pk2_alu(s, y, pk2_next(c)); return 2;
    case 7: pk2_push(c, s->pc); s->pc = y * 8; return 4;
    }
    s->fault = 1;
    return 1;
}

static void pk2_latch(pk2_core *c)
{
    pk2_state *s = &c->s;
    c->lcd_written = 0;
    unsigned on = (s->io[0xee] & s->io[0xef]) >> 7;
    if (s->on != on || s->contrast != (s->io[0xee] & 63)) {
        s->on = on;
        s->contrast = s->io[0xee] & 63;
        c->dirty = 1;
    }
    for (unsigned y = 0; y < 32; y++) {
        const uint8_t *src = &s->ram[0x400 + 16*y];
        if (memcmp(s->lcd[y], src, 10)) {
            memcpy(s->lcd[y], src, 10);
            c->dirty = 1;
        }
    }
}
static inline unsigned pk2_pixel(const pk2_state *s, unsigned x, unsigned y)
{
    return (s->lcd[y][x >> 2] >> (6 - 2*(x & 3))) & 3u;
}
/* F8 buzzer latch. Bit 6 enables it, the high bits select the octave.
 * The stream and all note/rest changes come from the running mask ROM. */
static inline unsigned pk2_tone(const pk2_state *s)
{
    unsigned v = s->io[0xf8], k = v & 15;
    if (!(v & 64) || k < 2 || k > 13) return 0;
    unsigned f = 523u << ((v >> 4) & 3);
    for (unsigned i = 2; i < k; ++i) f = (f * 69433u + 32768u) >> 16;
    return f;
}

/* Count in machine cycles. STOP is the normal idle loop: skip straight to
 * the next enabled clock edge, preserving the subsecond phase across saves. */
static inline unsigned pk2_wait(const pk2_state *s, unsigned n)
{
    if (s->second < n) n = s->second;
    for (int i = 0; i < 2; i++) if (s->timer[i] && s->timer[i] < n) n = s->timer[i];
    if (s->sound && s->sound < n) n = s->sound;
    if (s->adc && s->adc < n) n = s->adc;
    return n;
}
static inline void pk2_advance(pk2_state *s, unsigned n)
{
    if (n >= s->second) { s->second += PK2_MC; s->io[0xfe] |= PK2_RTC; }
    s->second -= n;
    for (unsigned i = 0; i < 2; i++) {
        if (!s->timer[i]) continue;
        if (n >= s->timer[i]) {
            s->io[0xfe] |= i ? PK2_TIMER : PK2_FRAME;
            s->timer[i] += (256u - s->io[0xf2+3*i]) * pk2_div(s->io[0xf1+3*i]);
        }
        s->timer[i] -= n;
    }
    if (s->sound) {
        if (n >= s->sound) { s->sound = 0; s->io[0xfe] |= PK2_SOUND; }
        else s->sound -= n;
    }
    if (s->adc) {
        if (n >= s->adc) { s->adc = 0; s->io[0xfe] |= PK2_ADC; }
        else s->adc -= n;
    }
}
static void pk2_run(pk2_core *c, uint32_t us)
{
    pk2_state *s = &c->s;
    uint64_t full = (uint64_t)us * PK2_MC + s->fraction;
    s->fraction = full % 1000000u;
    int64_t left = (int64_t)(full / 1000000u) - s->debt;
    while (left > 0 && !s->fault) {
        unsigned n, pending = s->io[0xfe] & s->io[0xff];
        if (s->stopped && (pending || (s->stopped == 1 && (s->io[0xfe] & s->io[0xfd])))) s->stopped = 0;
        if (s->stopped) n = pk2_wait(s, left > PK2_MC ? PK2_MC : (unsigned)left);
        else if (s->ime && pending) {
            unsigned irq = 0;
            while (!(pending & (1u << irq))) ++irq;
            s->io[0xfe] &= ~(1u << irq);
            s->ime = s->delay = 0;
            pk2_push(c, s->pc);
            s->pc = 0x40 + irq*8;
            n = 5;
        } else {
            n = pk2_instruction(c);
            if (s->delay && !--s->delay) s->ime = 1;
            if (s->stopped && c->lcd_written) pk2_latch(c);
        }
        pk2_advance(s, n);
        left -= n;
    }
    if (!s->fault) s->debt = (uint8_t)-left;
}
static inline bool pk2_valid(const pk2_state *s)
{
    return s->magic == PK2_MAGIC && !s->fault && s->pc < 0xc400 && s->sp >= 0xc000 && s->sp <= 0xc400 &&
           !(s->r[6] & 15) && s->ime <= 1 && s->delay <= 1 && s->stopped <= 2 && s->debt <= 5 &&
           s->steps_due <= 32 && s->step_us <= 40000 &&
           s->fraction < 1000000u && s->second && s->second <= PK2_MC && s->sound <= PK2_MC/32 &&
           s->adc <= PK2_MC/1024 && s->timer[0] <= 256*1024 && s->timer[1] <= 256*1024 && s->on <= 1 && s->contrast <= 63;
}
static inline void pk2_init(pk2_core *c, const uint8_t *rom)
{
    memset(c, 0, sizeof *c);
    c->rom = rom;
    c->s.magic = PK2_MAGIC;
    c->s.second = PK2_MC;
    c->s.sp = 0xc400;
    c->lcd_written = 1;
    c->dirty = 1;
}
#endif
