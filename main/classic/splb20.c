/* Sunplus SPLB20. See splb20.h for source attribution and clock units. */
#include "splb20.h"
#include <string.h>

enum { C=1, Z=2, I=4, D=8, B=16, V=64, N=128 };
enum { DIR=1, CFG=2, PA=3, INTEN=9, SYS=10, PRE=11, DIVIDER=12 };
enum { HALF=1, FAST=2, POWER=4, NORMAL=8, UNDER=16, NMI=128 };
enum { TIMER=16, XTAL=32, HALT=64, ROSC=128, Q=2048 };

static inline uint8_t code(const SplCore *c, unsigned a) { return c->rom[a & 0x7fff]; }
static inline uint16_t word(const SplCore *c, unsigned a) { return code(c,a) | code(c,a+1) << 8; }
static inline uint8_t port(const SplCore *c)
{
    const SplState *s=&c->s;
    return (s->io[PA] & ~s->io[DIR]) | (s->io[DIR] & c->s.pullup & ~s->keys);
}
static uint8_t rd(SplCore *c, uint16_t a)
{
    SplState *s=&c->s;
    if (a>=0x8000) return code(c,a);
    if (a>=0x80 && a<256) return s->ram[a-0x80];
    if (a<64) return s->lcd[a];
    if (a>=0x200 && (a&0xfff)<0x800) return s->data[a&0xfff];
    if (a==0x73) return port(c);
    if (a==0x79) {
        uint8_t v=s->pending | (s->io[INTEN]&NMI);
        s->pending=0;
        return v;
    }
    return (a>=0x70 && a<0x80) ? s->io[a-0x70] : 0;
}
static void wr(SplCore *c, uint16_t a, uint8_t v)
{
    SplState *s=&c->s;
    if (a>=0x80 && a<256) s->ram[a-0x80]=v;
    else if (a<64) s->lcd[a]=v;
    else if (a>=0x200 && (a&0x8fff)<0x800) s->data[a&0xfff]=v;
    else if (a>=0x70 && a<0x80) {
        switch (a) {
        case 0x70: case 0x71: case 0x73: case 0x76: case 0x79: case 0x7b: case 0x7e: break;
        case 0x72: s->sound=(v&0xc0)==0xc0; break;
        case 0x7a:
            s->stopped=(v & ~s->io[SYS]) & (HALT|ROSC);
            s->sound=(v&TIMER) && (s->io[CFG]&0xc0)==0xc0;
            break;
        case 0x7c: v&=15; break;
        default: return;
        }
        s->io[a-0x70]=v;
    }
}
static inline void push(SplCore *c, uint8_t v) { wr(c,c->s.sp--,v); }
static inline uint8_t pop(SplCore *c) { return rd(c,++c->s.sp); }
static inline void push16(SplCore *c, uint16_t v) { push(c,v>>8); push(c,v); }
static inline uint16_t pop16(SplCore *c) { uint16_t lo=pop(c); return lo | pop(c)<<8; }

static void interrupt(SplCore *c, unsigned mask)
{
    SplState *s=&c->s;
    if (!(s->io[INTEN]&mask)) return;
    s->pending|=mask;
    if (!(s->io[INTEN]&NMI)) return;
    if (s->stopped) {
        /* A crystal/key wake restarts at RESET, retaining RAM and status. */
        s->io[SYS]|=(s->io[SYS]&XTAL) ? 1 : 3;
        s->stopped=0;
        s->io[INTEN]&=~NMI;
        s->pc=word(c,0xfffc);
    } else {
        push16(c,s->pc); push(c,s->p);
        s->pc=word(c,0xfffa);
        s->io[SYS]&=~3;
    }
}
static void keys(SplCore *c, uint8_t down)
{
    uint8_t was=port(c);
    c->s.keys=down;
    uint8_t fall=was & ~port(c);
    if (fall&0xfe) interrupt(c,NORMAL);
    if (fall&1) interrupt(c,POWER);
}

/* Fold prescaler ticks, including multiple underflows, into each instruction.
 * A stopped CPU can skip directly to the next enabled wake source. */
static inline void advance(SplCore *c, uint32_t dt)
{
    SplState *s=&c->s;
    if (s->io[SYS]&TIMER) {
        if (dt<s->counter) s->counter-=dt;
        else {
            uint32_t elapsed=dt-s->counter;
            unsigned shift=11+s->io[DIVIDER];
            uint32_t n=1+(elapsed>>shift);
            s->counter=(n<<shift)-elapsed;
            if (n<=s->tc) s->tc-=n;
            else {
                n-=1+s->tc;
                uint32_t period=1+s->io[PRE];
                if (s->io[INTEN]&UNDER) {
                    interrupt(c,UNDER);
                    if (s->io[INTEN]&NMI)
                        for (uint32_t i=period;i<=n;i+=period) interrupt(c,UNDER);
                }
                s->tc=s->io[PRE]-(n<period?n:n%period);
            }
        }
    }
    if (s->half<=dt) {
        s->half+=c->clock*(Q/2);
        interrupt(c,HALF);
    }
    s->half-=dt;
    while (s->fast<=dt) {
        s->fast+=c->clock*(Q/128);
        interrupt(c,FAST);
    }
    s->fast-=dt;
}
static uint32_t idle_step(SplCore *c, uint32_t budget)
{
    SplState *s=&c->s;
    uint32_t step=(s->stopped&ROSC) ? c->clock/16 : Q;
    unsigned en=s->io[INTEN];
    if (en&NMI) {
        if ((en&HALF) && s->half<budget) budget=s->half;
        if ((en&FAST) && s->fast<budget) budget=s->fast;
        if ((en&UNDER) && (s->io[SYS]&TIMER)) {
            uint64_t until=s->counter+((uint64_t)s->tc<<(11+s->io[DIVIDER]));
            if (until<budget) budget=(uint32_t)until;
        }
    }
    return budget ? ((budget-1)/step+1)*step : step;
}
static inline uint8_t nz(SplState *s, uint8_t v)
{
    s->p=(s->p&~(N|Z)) | (v&N) | (v ? 0 : Z);
    return v;
}
static void add(SplState *s, uint8_t m, bool sub)
{
    int a=s->a, carry=s->p&C, dec=s->p&D;
    int t=a+(sub ? -m-1 : m)+carry;
    if (dec) {
        int low=(a&15)+(sub ? -(m&15)-1 : (m&15))+carry;
        if (sub) { if (low<0) t-=6; if (t<0) t-=0x60; }
        else if (low>9) t+=6;
    }
    unsigned p=(s->p&~(N|Z|C|V)) | (t&N) | (((a^m^(sub?0:128))&(a^t)&N)>>1);
    if (!sub && dec && t>0x99) t+=0x60;
    s->a=t;
    s->p=p | (s->a ? 0 : Z) | (sub ? t>=0 : t>255);
}
/* The branch has already been taken. Fold only whole additional iterations
 * of register countdowns or stable RAM polls. Hardware registers and LCD
 * memory may have side effects and are never treated as polling constants.
 * No interrupt, input boundary or terminating iteration is crossed. */
static unsigned loop_cycles(SplCore *c,int delta,unsigned op,unsigned branch,uint32_t left)
{
    SplState *s=&c->s;
    uint16_t pc=s->pc;
    if (pc<0x8000 || pc>0xfffa || left<8*Q) return branch;
    unsigned per,limit=~0u;
    int step=0;
    const uint8_t *p=c->rom+(pc-0x8000);
    if (op==0xd0 && delta==-3 && (p[0]==0xca || p[0]==0xe8)) {
        if (!s->x) return branch;
        step=p[0]==0xca?-1:1;
        limit=step<0?s->x-1:255-s->x;
        per=2+branch;
    } else if (op==0xd0 && delta==-5 && p[0]==0x85 && p[1]==0x7f && p[2]==0xca) {
        /* $7f is unimplemented (the same ignored write as in wr). */
        if (!s->x) return branch;
        step=-1;
        limit=s->x-1;
        per=5+branch;
    } else if (op==0xd0 && delta==-6 && p[0]==0xa9 && p[2]==0x25 && p[3]>=128) {
        unsigned a=p[1]&s->ram[p[3]-128];
        if (!a || a!=s->a || (s->p&N)!=(a&N)) return branch;
        per=5+branch;
    } else if (op==0xd0 && delta==-4 && p[0]==0xa5 && p[1]>=128) {
        unsigned a=s->ram[p[1]-128];
        if (!a || a!=s->a || (s->p&N)!=(a&N)) return branch;
        per=3+branch;
    } else if (op==0xf0 && delta==-6 && p[0]==0xa5 && p[1]>=128 && p[2]==0xc5 && p[3]>=128) {
        if (s->a!=s->ram[p[1]-128] || s->a!=s->ram[p[3]-128] || (s->p&(N|C))!=C)
            return branch;
        per=6+branch;
    } else return branch;
    if (s->half<left) left=s->half;
    if (s->fast<left) left=s->fast;
    if ((s->io[SYS]&TIMER) && (s->io[INTEN]&UNDER)) {
        uint64_t to=s->counter+((uint64_t)s->tc<<(11+s->io[DIVIDER]));
        if (to<left) left=(uint32_t)to;
    }
    unsigned cycles=left/Q;
    if (cycles<=branch) return branch;
    unsigned count=(cycles-branch)/per;
    if (count>limit) count=limit;
    if (count && step) s->x=nz(s,s->x+(int)count*step);
    return branch+count*per;
}

static inline unsigned instruction(SplCore *c, uint32_t left)
{
    SplState *s=&c->s;
    uint8_t op=code(c,s->pc++), v, b;
    unsigned cycles=2;
    uint16_t addr;
#define FETCH() code(c,s->pc++)
    switch (op) {
    case 0x00:
        s->p|=B; push16(c,s->pc+1); push(c,s->p); s->p|=I; s->pc=word(c,0xfffe); return 7;
    case 0x08: push(c,s->p); return 3;
    case 0x28: s->p=pop(c)&~32; return 4;
    case 0x48: push(c,s->a); return 3;
    case 0x68: s->a=nz(s,pop(c)); return 4;
    case 0x10: case 0x30: case 0x50: case 0x70:
    case 0x90: case 0xb0: case 0xd0: case 0xf0: {
        static const uint8_t flag[]={N,V,C,Z};
        int delta=(int8_t)FETCH();
        if (!!(s->p&flag[op>>6]) != !!(op&32)) return 2;
        addr=s->pc; s->pc+=delta;
        unsigned branch=3+((s->pc^addr)>255);
        if (delta<=-3 && delta>=-6 && (op==0xd0 || op==0xf0))
            return loop_cycles(c,delta,op,branch,left);
        return branch;
    }
    case 0x18: s->p&=~C; return 2;
    case 0x38: s->p|=C; return 2;
    case 0x58: s->p&=~I; return 2;
    case 0x78: s->p|=I; return 2;
    case 0xb8: s->p&=~V; return 2;
    case 0xf8: s->p|=D; return 2;
    case 0x20: push16(c,s->pc+1); s->pc=word(c,s->pc); return 6;
    case 0x40: s->p=pop(c)&~32; s->pc=pop16(c); return 6;
    case 0x60: s->pc=pop16(c)+1; return 6;
    case 0x4c: s->pc=word(c,s->pc); return 3;
    case 0x6c: addr=word(c,s->pc); v=rd(c,addr); s->pc=v | rd(c,addr+1)<<8; return 6;
    case 0x24: case 0x2c:
        if (op==0x24) { addr=FETCH(); cycles=3; }
        else { addr=word(c,s->pc); s->pc+=2; cycles=4; }
        v=rd(c,addr); s->p=(s->p&~(N|V|Z)) | (v&(N|V)) | ((s->a&v)?0:Z);
        return cycles;
    case 0x26: case 0x2a: case 0x66: case 0x6a:
        addr=0;
        if (op&8) v=s->a; else { addr=FETCH(); v=rd(c,addr); cycles=5; }
        b=s->p&C; s->p=(s->p&~C) | (op&64 ? v&1 : v>>7);
        v=nz(s,op&64 ? (v>>1)|(b<<7) : (v<<1)|b);
        if (op&8) s->a=v; else wr(c,addr,v);
        return cycles;
    case 0x81: case 0xa1:
        b=FETCH()+s->x; v=rd(c,b); addr=v | rd(c,(uint8_t)(b+1))<<8;
        if (op==0x81) wr(c,addr,s->a); else s->a=nz(s,rd(c,addr));
        return 6;
    case 0x85: case 0x86: case 0x95: case 0x8e:
        if (op==0x8e) { addr=word(c,s->pc); s->pc+=2; cycles=4; }
        else { addr=FETCH(); cycles=3; if (op==0x95) { addr=(uint8_t)(addr+s->x); cycles++; } }
        wr(c,addr,op&2 ? s->x : s->a);
        return cycles;
    case 0x8a: s->a=nz(s,s->x); return 2;
    case 0x9a: s->sp=s->x; return 2;
    case 0xaa: s->x=nz(s,s->a); return 2;
    case 0xba: s->x=nz(s,s->sp); return 2;
    case 0xca: s->x=nz(s,s->x-1); return 2;
    case 0xe8: s->x=nz(s,s->x+1); return 2;
    case 0xad: case 0xae: case 0xbd:
        addr=word(c,s->pc); s->pc+=2; cycles=4;
        if (op==0xbd) { cycles+=((addr&255)+s->x)>255; addr+=s->x; }
        v=nz(s,rd(c,addr)); if (op==0xae) s->x=v; else s->a=v;
        return cycles;
    case 0xc6: case 0xd6: case 0xe6:
        b=FETCH(); if (op==0xd6) b+=s->x;
        v=rd(c,b)+(op==0xe6 ? 1 : -1);
        wr(c,b,nz(s,v)); return 5+(op==0xd6);
    case 0xea: return 2;
    case 0x05: case 0x25: case 0x45: case 0x65: case 0xa5: case 0xa6: case 0xc5: case 0xe4: case 0xe5:
        v=rd(c,FETCH()); cycles=3; break;
    case 0x55: case 0xb5: case 0xd5:
        v=rd(c,(uint8_t)(FETCH()+s->x)); cycles=4; break;
    case 0x09: case 0x29: case 0x49: case 0x69: case 0xa2: case 0xa9: case 0xc9: case 0xe0: case 0xe9:
        v=FETCH(); break;
    default: s->illegal=op; return 2;
    }
#undef FETCH
    switch (op) {
    case 0x05: case 0x09: s->a=nz(s,s->a|v); break;
    case 0x25: case 0x29: s->a=nz(s,s->a&v); break;
    case 0x45: case 0x49: case 0x55: s->a=nz(s,s->a^v); break;
    case 0x65: case 0x69: case 0xe5: case 0xe9: add(s,v,op&128); break;
    case 0xa2: case 0xa6: s->x=nz(s,v); break;
    case 0xa5: case 0xa9: case 0xb5: s->a=nz(s,v); break;
    default:
        b=op>=0xe0 ? s->x : s->a;
        s->p=(s->p&~C) | (b>=v); nz(s,b-v); break;
    }
    return cycles;
}

void spl_reset(SplCore *c, const uint8_t *rom, unsigned clock, uint8_t pullup)
{
    memset(c,0,sizeof *c);
    c->rom=rom; c->clock=clock; c->s.pullup=pullup;
    c->s.pc=word(c,0xfffc); c->s.p=I;
}
bool spl_valid(const SplState *s, unsigned clock)
{
    return s->pc>=0x8000 && !s->illegal && !(s->p&32) && s->io[DIVIDER]<=15 && s->sound<2 &&
        !(s->stopped&~(HALT|ROSC)) && s->rem<1000000 && s->overshoot<clock/16 &&
        s->half<=clock*(Q/2) && s->fast<=clock*(Q/128) && s->counter<=(Q<<15);
}
unsigned spl_hz(const SplCore *c)
{
    const SplState *s=&c->s;
    if (!s->sound || !s->io[PRE]) return 0;
    unsigned period=(1u+s->io[PRE])<<s->io[DIVIDER];
    /* Match the Classic mixer passband. A latch can cross an inaudible
       divider while its two registers are written. Do not wake the panel. */
    unsigned hz=(c->clock+period/2)/period;
    return hz>40 && hz<8000 ? hz : 0;
}
void spl_run(SplCore *c, uint32_t us, uint8_t down, uint64_t start_ns,
             void (*tone)(uint64_t, unsigned))
{
    SplState *s=&c->s;
    if (s->keys!=down) keys(c,down);
    while (us) {
        unsigned slice=us>100000 ? 100000 : us;
        uint64_t scale=(uint64_t)c->clock*Q;
        uint64_t total=scale*slice+s->rem;
        uint32_t target=total/1000000;
        s->rem=total%1000000;
        uint32_t at=s->overshoot;
        while (at<target) {
            uint32_t dt;
            if (!s->stopped) {
                uint8_t old=s->sound, pre=s->io[PRE], div=s->io[DIVIDER];
                dt=instruction(c,target-at)*Q;
                if (tone && (old!=s->sound || (old && (pre!=s->io[PRE] || div!=s->io[DIVIDER]))))
                    tone(start_ns+(uint64_t)at*1000000000/scale,spl_hz(c));
            } else {
                if ((s->stopped&ROSC) && !(s->io[SYS]&XTAL)) { at=target; break; }
                dt=idle_step(c,target-at);
            }
            advance(c,dt);
            at+=dt;
        }
        s->overshoot=at-target;
        us-=slice;
        start_ns+=(uint64_t)slice*1000;
    }
}
