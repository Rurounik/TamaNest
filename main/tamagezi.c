// SPDX-License-Identifier: GPL-3.0-or-later
/* Banked 65C02 and LCD bus for the English Tamagezi cartridge. */
#include "tamagezi.h"
#include <string.h>
#ifdef TGZ_TRACE
#include <stdio.h>
extern void tgz_trace(Tgz *, int, int);
#define TRACE(r,v) tgz_trace(m,r,v)
#else
#define TRACE(r,v) ((void)0)
#endif

static inline uint16_t pair(const uint8_t *p) { return p[0] | (p[1] << 8); }

static inline uint16_t rgb444(unsigned c)
{
    unsigned r = (c >> 8) & 15, g = (c >> 4) & 15, b = c & 15;
    return ((r * 2 + (r >> 3)) << 11) | ((g * 4 + (g >> 2)) << 5) | (b * 2 + (b >> 3));
}

#include "tamagezi_labels.inc"

static inline void completed(Tgz *m)
{
    m->frames++;
    if (m->present && m->s.lit) m->present(m->s.fb);
}

static inline void pixel(Tgz *m, unsigned c)
{
    TgzState *s = &m->s;
    if (s->cx < TGZ_W && s->cy < TGZ_H)
        s->fb[s->cy * TGZ_W + s->cx] = rgb444(c);
    if (s->cx >= s->x1) {
        s->cx = s->x0;
        if (s->cy >= s->y1) {
            s->cy = s->y0;
            completed(m);
        } else s->cy++;
    } else s->cx++;
}

static void lcd(Tgz *m, uint8_t b)
{
    TgzState *s = &m->s;
    switch (s->cmd) {
    case 0x2a:
        if (s->arg == 1) s->x0 = b;
        if (s->arg == 3) s->x1 = b;
        s->arg++;
        break;
    case 0x2b:
        if (s->arg == 1) s->y0 = b;
        if (s->arg == 3) s->y1 = b;
        s->arg++;
        break;
    case 0x2c:
        if (s->arg == 1) pixel(m, (s->partial << 4) | (b >> 4));
        if (s->arg == 2) pixel(m, ((s->partial & 15) << 8) | b);
        s->partial = b;
        if (++s->arg == 3) s->arg = 0;
        break;
    }
}

/* Channels 2 and 3 latch independent source/destination descriptors.
 * 0x8000 is the local RAM bus, 0xc0 is the LCD's external chip select. */
static void dma(Tgz *m)
{
    TgzState *s = &m->s;
    unsigned src = s->dma[0][0], sb = s->dma[0][1];
    unsigned dst = s->dma[1][0], db = s->dma[1][1];
    unsigned n = pair(s->ram + 0x5c) + 1u;
    TRACE(0x100,n);
    if (sb == 0x8000 && db == 0xc0 && dst == 0xc100 && src+n <= sizeof s->ram) {
        /* A complete packed RGB444 scanline is the common DMA case. */
        if (n==240 && s->cmd==0x2c && !s->arg && !s->cx && !s->x0 &&
            s->x1==TGZ_W-1 && s->cy<TGZ_H) {
            uint16_t *out = s->fb + TGZ_W*s->cy;
            const uint8_t *p = s->ram+src;
            for (int x=0;x<TGZ_W;x+=2,p+=3) {
                out[x] = rgb444((p[0]<<4) | (p[1]>>4));
                out[x+1] = rgb444(((p[1]&15)<<8) | p[2]);
            }
            s->partial = p[-1];
            if (s->cy>=s->y1) { s->cy = s->y0; completed(m); }
            else s->cy++;
        } else for (unsigned i=0; i<n; ++i) lcd(m,s->ram[src+i]);
    } else if (sb < 128 && db == 0x8000 && dst+n <= sizeof s->ram) {
        unsigned offset = (sb << 15) | (src & 0x7fff);
        if (offset+n > TGZ_ROM_BYTES) { m->fault = 4; return; }
        while (n) {
            unsigned chunk = 65536 - (offset & 65535);
            if (chunk > n) chunk = n;
            memcpy(s->ram+dst,m->rom[offset>>16]+(offset&65535),chunk);
            dst += chunk;
            offset += chunk;
            n -= chunk;
        }
    } else m->fault = 5;
}

/* The two serial peripherals share a GPIO port. Pins 0/1 transfer
 * a two-byte request and a one-byte check value, 3/4 are a 24C02. */
static void port(TgzState *s, uint8_t old, uint8_t v)
{
    if (!(old & 2) && (v & 2)) {
        if (s->ram[9] & 1) {
            if (s->tx_bits < 8) s->tx = (s->tx << 1) | (v & 1);
            if (++s->tx_bits == 9) {
                uint8_t n = 0u - s->tx;
                s->reply = (n << 4) | (n >> 4);
                s->tx_bits = 0;
            }
        } else {
            s->input = s->reply >> 7;
            s->reply <<= 1;
        }
    }
    if ((old & v & 2) && ((old ^ v) & 1)) s->tx_bits = 0;

    if ((old & v & 16) && ((old ^ v) & 8) && (s->ram[9] & 8)) {
        s->ee_stage = (v & 8) ? 0 : 1;
        s->ee_bits = 0;
    }
    if (!s->ee_stage || (old & 16) || !(v & 16)) return;
    if (s->ee_bits == 8) {
        s->ee_bit = 0;
        if (s->ee_stage == 1) s->ee_stage = (s->ee_byte & 1) ? 4 : 2;
        else if (s->ee_stage == 2) { s->ee_ptr = s->ee_byte; s->ee_stage = 3; }
        else if (s->ee_stage == 3) s->eeprom[s->ee_ptr++] = s->ee_byte;
        else s->ee_ptr++;
        s->ee_bits = 0;
    } else {
        s->ee_bit = (s->eeprom[s->ee_ptr] >> (7-s->ee_bits)) & 1;
        s->ee_byte = (s->ee_byte << 1) | ((v >> 3) & 1);
        s->ee_bits++;
    }
}

/* Channels 1 and 2. The cartridge feeds signed differences through a
 * positive and a negative port, or raw PCM through the even port. It
 * performs its own unpacking and sequencing in the two FIFO handlers. */
static void fifo_put(TgzState *s, unsigned a, uint8_t v)
{
    unsigned i = (a - 0x42) >> 1;
    TgzDac *d = s->dac+i;
    if (d->count == 16) return;
    if (s->ram[0xcb] & (4u << (2*i))) {
        d->level += (a & 1) ? -(int)v : v;
        if (d->level < -512) d->level = -512;
        if (d->level > 511) d->level = 511;
    } else d->level = 2 * (int8_t)v;
    d->fifo[(d->head + d->count) & 15] = d->level;
    d->count++;
}

static void sound_advance(Tgz *m,int cycles)
{
    TgzState *s = &m->s;
    if (cycles<s->sample_timer) {
        unsigned mask=s->ram[0x28]&6;
        /* Most instructions finish before either voice needs service.
         * Keep both DAC phases exact even with overlapping effects. */
        if ((!(mask&2) || cycles<s->dac[0].timer) &&
            (!(mask&4) || cycles<s->dac[1].timer)) {
            s->sample_timer-=cycles;
            if (mask&2) s->dac[0].timer-=cycles; else s->dac[0].out=0;
            if (mask&4) s->dac[1].timer-=cycles; else s->dac[1].out=0;
            return;
        }
    }
    while (cycles > 0) {
        int take = cycles < s->sample_timer ? cycles : s->sample_timer;
        cycles -= take;
        s->sample_timer -= take;
        for (int i=0;i<2;i++) {
            TgzDac *d = s->dac+i;
            if (s->ram[0x28] & (2<<i)) {
                d->timer -= take;
                if (d->timer <= 0) {
                    int period = 4096 - (pair(s->ram + 0x22 + 2*i) & 4095);
                    d->timer += period < 250 ? 250 : period;
                    m->prior[i]=d->out;
                    if (d->count) {
                        d->out = d->fifo[d->head];
                        d->head = (d->head+1) & 15;
                        d->count--;
                    }
                }
            } else d->out = 0;
        }
        if (!s->sample_timer) {
            s->sample_timer = TGZ_HZ/32000;
            if (!m->sample) continue;
            int sum = 0;
            for (int i=0;i<2;i++) {
                const TgzDac *d=s->dac+i;
                int v=d->out;
                /* The common 506-cycle DAC period is not an integer
                 * multiple of the 250-cycle mixer period. Reconstruct
                 * at the DAC's fractional position in processed modes.
                 * Only the output tap has a one-DAC-sample delay. */
                if (m->linear_audio && (s->ram[0x28]&(2<<i))) {
                    int span=4096-(pair(s->ram+0x22+2*i)&4095);
                    if (span<250) span=250;
                    if (d->timer>0 && d->timer<=span)
                        v+=(m->prior[i]-v)*d->timer/span;
                }
                sum+=v*(s->ram[0x49+i]&63);
            }
            if (sum > 32767) sum = 32767;
            if (sum < -32768) sum = -32768;
            m->sample((int16_t)sum);
        }
    }
}

static uint8_t io_read(Tgz *m, unsigned a)
{
    TgzState *s = &m->s;
    TRACE(a,-1);
    switch (a) {
    case 0x00: return (s->ram[0] | 7) & ~(s->keys | m->ir_low);
    case 1: {
        uint8_t v = s->ram[1];
        if (!(s->ram[9] & 1)) v = (v & ~1) | s->input;
        if (!(s->ram[9] & 8)) v = (v & ~8) | (s->ee_bit << 3);
        return v;
    }
    case 0x2e: return s->pending;
    case 0x2f: return s->rtc[s->ram[0x2e] >> 5];
    case 0x43: case 0x45: return s->dac[(a-0x43)>>1].count<=8 ? 32 : 0;
    case 0x7b: return s->ram[a] | 8;
    default: return s->ram[a];
    }
}

static void io_write(Tgz *m, unsigned a, uint8_t v)
{
    TgzState *s = &m->s;
    TRACE(a,v);
    if (a == 1) port(s,s->ram[1],v);
    s->ram[a] = v;
    switch (a) {
    case 0x2e: if (v & 0x10) s->pending = 0; break;
    case 0x2f: s->rtc[s->ram[0x2e] >> 5] = v; break;
    case 0x58: case 0x59: case 0x5a: case 0x5b:
        s->dma[s->ram[0x5e]&1][(a-0x58)>>1] = pair(s->ram + (a&~1));
        break;
    case 0x42: case 0x43: case 0x44: case 0x45: fifo_put(s,a,v); break;
    case 0x28:
        if (m->stream_audio && (v&6)) m->release_cycles=TGZ_RELEASE;
        for (unsigned i=0;i<2;i++) if (!(v & (2u<<i))) {
            m->prior[i]=0;
            memset(&s->dac[i],0,sizeof s->dac[i]);
        }
        break;
    case 0x5d: dma(m); break;
    }
}

static inline uint8_t program(Tgz *m, uint16_t a)
{
    unsigned b = m->s.ram[0x32];
    return m->rom[b >> 2][((b & 3) << 14) | (a & 0x3fff)];
}

static inline uint8_t rd(Tgz *m, uint16_t a)
{
    uint8_t *r = m->s.ram;
    if (a < 0x80) return io_read(m,a);
    if (a < sizeof m->s.ram) return r[a];
    if (a < 0x4000) return 0xff;
    if (a < 0x8000) return program(m,a);
    return m->rom[(r[0x34]&127) >> 1][((r[0x34]&1) << 15) | (a & 0x7fff)];
}

static inline void wr(Tgz *m, uint16_t a, uint8_t v)
{
    TgzState *s = &m->s;
    if (a < 0x80) { io_write(m,a,v); return; }
    if (a < sizeof s->ram) { s->ram[a] = v; return; }
    if (s->ram[0x34] == 0xc0) {
        if (a == 0x8000) {
            TRACE(0x101,v);
            s->arg = 0;
            s->cmd = v;
            if (v == 0x2c) { s->cx=s->x0; s->cy=s->y0; }
            if (v == 0x28 || v == 0x10) s->lit = 0;
            if (v == 0x29 && !s->lit) {
                s->lit = 1;
                if (m->present) m->present(s->fb);
            }
        } else if (a == 0xc100) lcd(m,v);
    }
}

enum {FC=1,FZ=2,FI=4,FD=8,FB=16,FU=32,FV=64,FN=128};
#define PC (m->s.pc)
#define A (m->s.a)
#define X (m->s.x)
#define Y (m->s.y)
#define P (m->s.p)
#define S (m->s.sp)
static inline uint8_t fetch(Tgz *m)
{
    uint16_t a = PC++;
    if (a >= 0x4000 && a < 0x8000)
        return program(m,a);
    return rd(m,a);
}
static inline uint16_t fetch16(Tgz *m) { unsigned lo=fetch(m); return lo | (fetch(m)<<8); }
static inline uint16_t word(Tgz *m,uint16_t a) { unsigned lo=rd(m,a); return lo | (rd(m,a+1)<<8); }
static inline uint16_t zp16(Tgz *m,uint8_t a) { unsigned lo=rd(m,a); return lo | (rd(m,(uint8_t)(a+1))<<8); }
static inline void push(Tgz *m,uint8_t v) { m->s.ram[256+S--]=v; }
static inline uint8_t pop(Tgz *m) { return m->s.ram[256+(++S)]; }
static inline void push16(Tgz *m,uint16_t v) { push(m,v>>8); push(m,v); }
static inline uint16_t pop16(Tgz *m) { unsigned lo=pop(m); return lo | (pop(m)<<8); }
static inline void set_flag(Tgz *m,int f,bool b) { P = b ? P|f : P&~f; }
static inline uint8_t nz(Tgz *m,uint8_t v) { P = (P & ~(FN|FZ)) | (v&FN) | (v ? 0 : FZ); return v; }
static inline void compare(Tgz *m, uint8_t x, uint8_t v) { set_flag(m,FC,x>=v); nz(m,x-v); }
static inline int branch(Tgz *m,bool take)
{
    int8_t rel = (int8_t)fetch(m);
    if (!take) return 0;
    uint16_t old = PC;
    PC += rel;
    return 1 + ((PC ^ old) >> 8 != 0);
}
static inline void adc(Tgz *m, uint8_t v)
{
    int carry = P & FC, sum = A + v + carry;
    set_flag(m,FV,~(A^v) & (A^sum) & 128);
    if (P & FD) {
        if ((A&15)+(v&15)+carry > 9) sum += 6;
        if (sum > 0x99) sum += 0x60;
    }
    set_flag(m,FC,sum>255);
    A = nz(m,sum);
}
static inline void sbc(Tgz *m, uint8_t v)
{
    int borrow = !(P & FC), diff = A - v - borrow;
    set_flag(m,FV,(A^v) & (A^diff) & 128);
    set_flag(m,FC,diff >= 0);
    if (P & FD) {
        bool under = diff < 0;
        if ((A&15) < (v&15)+borrow) diff -= 6;
        if (under) diff -= 0x60;
    }
    A = nz(m,diff);
}
static inline void irq_return(Tgz *m)
{
    P = (pop(m) | FU) & ~FB;
    PC = pop16(m);
    m->s.ram[0x32] = m->s.irq_bank;
    m->s.in_irq = 0;
}
static void irq(Tgz *m,int vector)
{
    TgzState *s = &m->s;
    s->wait = 0;
    s->in_irq = 1;
    s->irq_bank = s->ram[0x32];
    s->ram[0x32] = 0;
    push16(m,PC);
    push(m,P);
    P = (P | FI) & ~FD;
    PC = pair(m->rom[0] + vector);

}
#ifndef TGZ_REFERENCE
static inline bool block_fits(const Tgz *m,int cost)
{
    const TgzState *s=&m->s;
    if (s->budget<cost || s->timer<cost) return false;
    if (s->ram[0x28]&6) for (int i=0;i<2;i++) {
        if (!(s->ram[0x28]&(2<<i))) continue;
        const TgzDac *d=s->dac+i;
        /* The FIFO IRQ asserts at eight remaining entries. Each
         * additional entry beyond nine buys at least 250 cycles. */
        if (d->timer+(d->count>9?(d->count-9)*250:0)<cost) return false;
    }
    return true;
}

/* EN FIFO service, two differential samples. Decode with the actual
 * cartridge tables. Only apply this when the whole handler fits before
 * the next DAC read. The outputs are then identical even if a 32 kHz
 * mixer sample falls inside the handler. End markers, address changes,
 * raw PCM and interrupted handlers always use the instruction path. */
static int fifo_step(Tgz *m)
{
    TgzState *s=&m->s;
    unsigned ch=PC==0x68a6;
    uint8_t *r=s->ram;
    TgzDac *d=s->dac+ch;
    if (!s->in_irq || r[0x32] || S<4 || !(r[0x28]&(2<<ch)) || d->count>8 ||
        !(r[0xcb]&(4u<<(2*ch))) || (r[0xcd+ch]&1) || (r[0xd6]&(2<<ch)) ||
        s->budget<191 || s->timer<191 || d->timer<=191) return 0;
    uint8_t *ptr=r+0xc2+2*ch;
    unsigned addr=pair(ptr);
    if (addr<0x8000 || *ptr==255) return 0;
    unsigned bank=r[0x579+ch]&127;
    unsigned code=m->rom[bank>>1][((bank&1)<<15)|(addr&32767)];
    const uint8_t *table=m->rom[0]+0x2ed6;
    unsigned a=r[0x57d+ch]|(code&7);
    unsigned b=table[256+a]|((code>>4)&7);
    uint8_t lo=table[a],hi=table[b];
    if (((code&8) && !lo) || ((code&128) && !hi)) return 0;
    uint8_t *top=r+256+S;
    top[0]=A; top[-1]=Y; top[-2]=r[0x34]; top[-3]=r[0x35];
    ++*ptr;
    r[0xd3+ch]=code;
    r[0x57d+ch]=table[256+b];
    io_write(m,0x42+2*ch+((code>>3)&1),lo);
    io_write(m,0x42+2*ch+(code>>7),hi);
    irq_return(m);
    return 188+ch+((code>>3)&1)+(code>>7);
}
#endif
#include "tamagezi_video.inc"

#ifndef TGZ_REFERENCE
#include "tamagezi_poll.inc"

/* Static item pages poll these helpers many thousands of times per
 * second even though they no longer draw. Batch the EN divider and
 * empty status search only when no deadline falls inside the block. */
static int poll_step(Tgz *m)
{
    TgzState *s=&m->s;
    uint8_t *r=s->ram;
    if ((P&FD) || !block_fits(m,PC==0x54ce?85:249)) return 0;
    if (PC==0x54ce && !r[0x32]) {
        for (int i=0;i<6;i++) if (r[0x4d4+i]) return 0;
        A=0;
        X=6;
        compare(m,X,6);
        PC=0x54e3;
        return 85;
    }
    if (PC!=0x7b24 || r[0x32]!=10) return 0;
    unsigned q=r[0xf8], rem=r[0xf9], div=r[0xfa];
    int cost=177;
    /* ASL/ROL discard a ninth bit before CMP. Keep the carry and
     * overflow left by the last comparison and subtraction. */
    for (int bit=0;bit<8;bit++) {
        rem=((rem<<1)|(q>>7))&255;
        q=(q<<1)&255;
        set_flag(m,FC,rem>=div);
        if (rem>=div) {
            set_flag(m,FV,(rem^div)&(rem^(rem-div))&128);
            rem-=div;
            q++;
            cost+=9;
        }
    }
    r[0xfc]=q;
    r[0xfd]=A=rem;
    X=nz(m,0);
    PC=0x7b44;
    return cost;
}

/* The two hot sprite loops in the checked EN ROM paint a pixel into
 * the 240-byte RGB444 scanline. Batch one iteration only when no IRQ
 * or caller boundary can intervene. Account for flags, scratch RAM,
 * JSR stack writes, clip conditions and branch costs as in step(). */
static int sprite_step(Tgz *m)
{
    TgzState *s = &m->s;
    uint8_t *r = s->ram;
    if (r[0x32]!=11 || (P&FD) || S<3) return 0;
    if (PC==0x4298) {
        /* Restore the compressed stream cursor after a repeated run. */
        if (S==255 || !block_fits(m,9)) return 0;
        Y=nz(m,pop(m)+1);
        PC=0x4316;
        return 9;
    }
    if (PC==0x425d) {
        /* Run header. Preserve the stacked Y across repeated pixels. */
        unsigned addr=(uint16_t)(pair(r+0x8a)+Y);
        if (addr<0x8000 || addr==65535 || Y==255 || !block_fits(m,40)) return 0;
        uint8_t op=rd(m,addr);
        r[0x441]=A=op&127;
        Y=nz(m,Y+1);
        if (!(op&128)) { PC=0x42e4; return 23; }
        A=nz(m,rd(m,addr+1));
        if (!A) { PC=0x429d; return 30; }
        set_flag(m,FC,A&128);
        X=A=nz(m,A<<1);
        push(m,Y);
        PC=0x4272;
        return 36;
    }
    if (PC==0x4316) {
        /* Continue this row, or commit its compressed-byte cursor. */
        if (!block_fits(m,56) || r[0x478]>246 || S>253) return 0;
        A=r[0x442]; compare(m,A,r[0x471]);
        if (!(P&FC)) { PC=0x425d; return 13; }
        X=r[0x478];
        A=Y; P&=~FC; adc(m,r[0x650+X]);
        r[0x650+X]=A;
        A=r[0x651+X]; adc(m,0); r[0x651+X]=A;
        PC=pop16(m)+1;
        return 45;
    }
    if (!block_fits(m,PC==0x4408?70:PC==0x429d?105:250)) return 0;
    if (PC==0x429d) {
        /* Transparent RLE run. The packed destination advances by
         * three bytes every two pixels, including a possible half. */
        unsigned n=r[0x441];
        if (!n || n>=128) return 0;
        uint8_t x=r[0x443]=r[0x475]+r[0x442];
        unsigned next=pair(r+0x8c)+n+(n>>1);
        int cost=72;
        if (x&1) {
            cost=80;
            if (n&1) {
                cost=100+((next&255)==255?5:0);
                next++;
                r[256+S]=0x42; r[256+S-1]=0xcd;
            }
        }
        r[0x8c]=next; r[0x8d]=next>>8;
        P&=~FC; A=r[0x442]; adc(m,n); r[0x442]=A;
        Y=nz(m,Y+1); PC=0x4316;
        return cost;
    }
    if (PC==0x4408) {
        /* Scanline culling. Leave the active object for the ROM to load. */
        uint8_t off = r[0x47f];
        if ((off>>2) >= r[0x52b]) {
            if (S>253) return 0;
            A=off>>2;
            compare(m,A,r[0x52b]);
            PC=pop16(m)+1;
            return 21;
        }
        if (off>0xb0) return 0;
        Y = off;
        int cost = 27;
        if (r[0x74e + off]!=255) {
            A = r[0x479];
            P |= FC;
            sbc(m,r[0x74d+off]);
            compare(m,A,r[0x74f+off]);
            if (!(P & FC)) { PC = 0x4428; return 42; }
            cost = 43;
        }
        r[0x47f] += 4;
        A = r[0x478];
        P &= ~FC;
        adc(m,6);
        r[0x478] = A;
        return cost+27;
    }
    unsigned d = pair(r+0x8c);
    uint8_t x = r[0x475] + r[0x442];
    if (x>=TGZ_W || d<0x300 || d>=0x3f0) return 0;
    bool literal = PC==0x42e4;
    uint8_t index = X;
    if (literal) {
        uint16_t at = pair(r+0x8a)+Y;
        if (at<0x8000) return 0;
        uint8_t v = rd(m,at);
        if (!v) {
            /* Transparent literal. No palette lookup or pixel write.
             * Both JSRs use the same two stack bytes. */
            A=r[0x475];
            P&=~FC;
            adc(m,r[0x442]);
            r[0x443]=x;
            P&=~FC;
            A=x&1;
            r[256+S]=0x43;
            r[255+S]=0x09;
            d+=1+A;
            r[0x8c]=d;
            r[0x8d]=d>>8;
            Y++;
            r[0x442]++;
            nz(m,--r[0x441]);
            if (!r[0x441]) PC=0x4313;
            return 72+20*A+(r[0x441]?2:0);
        }
        index = v<<1;
    }
    unsigned palette = pair(r+0x8e) + index;
    if (palette<0x4000 || palette>=0xffff) return 0;
    uint8_t hi = rd(m,palette), lo = rd(m,palette+1);
    if (literal) {
        X = index;
        r[256+S-2] = 0xfb;
        Y++;
    } else Y = 1;
    r[0x443] = x;
    A = x & 1;
    P &= ~(FV|FC);
    if (A) {
        P |= (lo >> 3) & 1;
        r[0x444] = hi >> 4;
        r[0x445] = (hi<<4) | (lo>>4);
        r[d] = (r[d] & 0xf0) | r[0x444];
        r[d+1] = r[0x445];
    } else {
        P |= FC;
        r[0x444] = r[d] = hi;
        r[0x445] = lo;
        r[d+1] = (r[d+1] & 15) | lo;
    }
    r[256+S] = literal ? 0x43 : 0x42;
    r[256+S-1] = literal ? 0x09 : 0x8f;
    d += 1+A;
    r[0x8c] = d;
    r[0x8d] = d>>8;
    r[0x442]++;
    nz(m,--r[0x441]);
    int cost = 18 + (literal ? 24 : 6) + (A ? 140 : 93)
             + 8 + (A ? 21 : 1) + (literal ? 22 : 20) + 15;
    if (r[0x441]) cost += literal ? 2 : 1;
    else PC = literal ? 0x4313 : 0x4298;
    return cost;
}
#endif

static int step(Tgz *m)
{
    TgzState *s = &m->s;
    uint8_t v,t;
    uint16_t ea;
#ifndef TGZ_REFERENCE
    int cycles=0;
    switch (PC) {
    case 0x600: case 0x611: case 0x546b: case 0x548d:
    case 0x4c5d: case 0x4c74:
        cycles=room_step(m); break;
    case 0x7b24: case 0x54ce:
        cycles=poll_step(m); break;
    case 0x658e: case 0x68a6:
        cycles=fifo_step(m); break;
    case 0x4272: case 0x42e4: case 0x4408: case 0x4298:
    case 0x429d: case 0x425d: case 0x4316:
        cycles=sprite_step(m); break;
    case 0x43ee: case 0x43f4: case 0x4428:
    case 0x43f1: case 0x43f7: case 0x442b: case 0x442e:
        if (m->fast_video) cycles=video_step(m);
        break;
    }
    if (cycles) return cycles;
#endif
    TRACE(0x102,PC);
    uint8_t op = fetch(m);
    #include "tamagezi_cpu.inc"
}

void tgz_reset(Tgz *m, const uint8_t *const pages[64])
{
    memset(m,0,sizeof *m);
    memcpy(m->rom,pages,sizeof m->rom);
    memset(m->s.eeprom,0xff,256);
    S = 255;
    P = FI | FU;
    PC = pair(m->rom[0] + 0x3ffc);
    m->s.timer = TGZ_TICK;
    m->s.sample_timer = TGZ_HZ/32000;
}

/* Keep the 64 Hz key scan and the seconds register independent of the
 * rollover IRQ. EN $49ac copies $2e bits 0..2 into $92 bits 1..3.
 * $4cab dispatches these to $4d6e (one minute of care), $4e12
 * (hourly save) and $4cd5 (calendar day). Latch all coincident edges. */
enum { TGZ_RTC_MINUTE=1, TGZ_RTC_HOUR=2, TGZ_RTC_DAY=4 };
static void timer_tick(TgzState *s)
{
    if (s->ram[0x3e] & 64) s->key_tick = 1;
    if (++s->ticks < 64) return;
    s->ticks = 0;
    if (++s->rtc[0] < 60) return;
    s->rtc[0] = 0;
    s->pending |= TGZ_RTC_MINUTE;
    if (++s->rtc[1] < 60) return;
    s->rtc[1] = 0;
    s->pending |= TGZ_RTC_HOUR;
    if (++s->rtc[2] < 24) return;
    s->rtc[2] = 0;
    s->pending |= TGZ_RTC_DAY;
}

static inline bool interrupt(Tgz *m)
{
    TgzState *s = &m->s;
    /* A dark hourly save clears the wake flag at $5679 just before
     * WAI. Keep a physical press latched until the cartridge can
     * consume it. A timer alone must never synthesize a button. */
    if (s->press && (s->ram[0x3e]&1) && (s->wait || s->lit)) {
        s->press = 0;
        irq(m,0x3ff8);
    } else if (s->pending && (s->ram[0x3f]&128)) {
        irq(m,0x3fda);
    } else if (s->key_tick) {
        /* EN, Send > Goods. After testing A at $0a:609c, an empty
         * poll still clears $05e0 at $60c4. If the final debounce
         * sample arrives inside that poll, keep its IRQ pending until
         * the clear has executed. Never replay a key or delay a transfer. */
        if (s->keys==1 && !s->wait && s->pc>=0x609f && s->pc<=0x60c4 &&
            s->ram[0x32]==0x0a && s->ram[0x80]==0x85 && s->ram[0x81]==0x82 &&
            s->ram[0xab]==3 && !(s->ram[0xae]&1) && !s->ram[0x5e0] &&
            s->ram[0x5e4]==2 && s->ram[0x5e3]==1 && !(s->ram[0x5e1]&1))
            return false;
        s->key_tick = 0;
        if (!(s->ram[0x3e]&64)) return false;
        irq(m,0x3fec);
    } else if ((s->ram[0x28]&2) && (s->ram[0x3e]&4) && s->dac[0].count<=8) {
        irq(m,0x3ff4);
    } else if ((s->ram[0x28]&4) && (s->ram[0x3e]&8) && s->dac[1].count<=8) {
        irq(m,0x3ff2);
    } else if (m->ir_irq) {
        /* EN uses a timer for the carrier and PA3 edges for decoding.
         * Keep pending events behind audio, separate from wake keys. */
        unsigned event=m->ir_irq;
        m->ir_irq=0;
        if (!(s->ram[0x28]&8) || !s->lit || (s->ram[0x84]&8)) return false;
        if (event==TGZ_IR_TIMER) {
            if (!(s->ram[0x3e]&16)) return false;
            irq(m,0x3ff0);
        } else {
            if (!(s->ram[0x3e]&1)) return false;
            m->ir_low=event==TGZ_IR_FALL ? 8 : 0;
            irq(m,0x3ff8);
        }
    } else return false;
    return true;
}

void tgz_run(Tgz *m,int cycles,uint8_t keys)
{
    TgzState *s = &m->s;
    if ((s->wait || (s->ram[0x84] & 8)) && (keys & ~s->keys & 7)) s->press = 1;
    s->keys = keys & 7;
    s->budget += cycles;
    while (s->budget > 0 && !m->fault) {
        int n;
        if (!(P & FI) && !s->in_irq && interrupt(m)) n = 7;
        else if (s->wait) {
            n=s->budget<s->timer?s->budget:s->timer;
            /* WAI ends on audio IRQs too. Do not drain a live FIFO
             * all the way to the 64 Hz key scan before checking. */
            if (s->ram[0x28]&6) for (int i=0;i<2;i++) {
                if (!(s->ram[0x28]&(2<<i))) continue;
                int edge=s->dac[i].timer;
                if (edge<n) n=edge>0?edge:1;
            }
        } else {
            /* A render shortcut always consumes the original cycle count. */
            n=step(m);
        }
        s->budget -= n;
        s->timer -= n;
        if (s->timer <= 0) {
            s->timer += TGZ_TICK;
            timer_tick(s);
        }
        if (s->ram[0x28]&6) sound_advance(m,n);
        else if (m->release_cycles>0) {
            /* Keep short rests between notes in the PCM timeline and
             * provide silence for the final filter decay. Never run a
             * 32 kHz output loop through a long WAI. */
            int part=n<m->release_cycles ? n : m->release_cycles;
            m->release_cycles-=part;
            sound_advance(m,part);
        }
    }
}


bool tgz_state_valid(const TgzState *s)
{
    if (s->timer <= 0 || s->timer > TGZ_TICK || s->ticks >= 64 ||
        s->sample_timer < 1 || s->sample_timer > TGZ_HZ/32000 ||
        s->budget > 0 || s->budget < -1024 || s->ee_bits > 8 ||
        s->ee_stage > 4 || s->in_irq > 1 || s->wait > 1 || s->lit > 1) return false;
    for (unsigned i=0;i<2;i++)
        if (s->dac[i].head >= 16 || s->dac[i].count > 16 ||
            s->dac[i].timer < 0 || s->dac[i].timer > 4096) return false;
    return true;
}

/* After WAI at $5691 the EN ROM checks the button and hour latch.
 * Minute-only IRQs return to WAI without lighting the LCD. $578c
 * accounts for elapsed minutes at the hour or on a button wake.
 * Stop the board's sleep before each minute to dispatch the IRQ. */
int64_t tgz_sleep_us(const Tgz *m)
{
    const TgzState *s = &m->s;
    if (m->fault || m->release_cycles>0 || !s->wait || s->pc != 0x5692 || s->ram[0x32] || s->lit ||
        s->in_irq || (s->p & FI) || s->keys || s->press || s->pending || s->key_tick ||
        s->ram[0x3e] != 1 || s->ram[0x3f] != 0x80 || (s->ram[0x28]&6) ||
        !(s->ram[0x84]&8) || (s->ram[0x9f]&8) || (s->ram[0x92]&4) ||
        s->rtc[0] >= 60 || s->ticks >= 64) return 0;
    int ticks = (60-s->rtc[0])*64 - s->ticks;
    int64_t left = (int64_t)(ticks-1)*TGZ_TICK + s->timer - s->budget;
    return left*1000000 / TGZ_HZ;
}
