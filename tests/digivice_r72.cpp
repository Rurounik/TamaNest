// SPDX-License-Identifier: GPL-3.0-or-later
// g++ -std=c++20 -O2 -Wno-subobject-linkage -Icomponents/dmc -Icomponents/dmc/compat tests/digivice_r72.cpp components/dmc/isa/unsp_amalgam.cpp -o /tmp/dvr72
// /tmp/dvr72 your-digivice.bin
#include "digivice.cpp"
#include "digivice_test_rom.h"
#include <cassert>
#include <random>
#include <vector>

static void clocks(Digivice *d) {
    auto &g=d->pace;
    assert(g.verified);
    H *p=d->ram;
    U base=200;
    const U ticks=d->model==DV_25?199:200;
    assert(g.period==ticks);
    p[base+11]=ticks;p[base+12]=ticks-50;
    for(U i=0;i<65536;i++) {
        g.clear();
        g.observe(H(i),base);
        assert(g.credit==0);
        g.observe(H(i+ticks),base);
        assert(!g.credit);
        g.observe(H(i+2*ticks+20),base);
        p[base+9]=H(i+2*ticks+20);p[base-1]=50;
        g.settle(p,base-2,base);
        assert(p[base-1]==34 && !g.armed);
        g.settle(p,base-2,base);
        assert(p[base-1]==34);
        g.observe(H(i+3*ticks+4),base);assert(g.credit==4);
        p[base+9]=H(i+3*ticks+4);p[base-1]=1;p[base+12]=ticks-1;
        g.settle(p,base-2,base);
        assert(p[base-1]==1);p[base+12]=ticks-50;
        g.observe(H(i+1250),base);assert(!g.credit);
        g.observe(H(i+1270+ticks),base);p[base-1]=52;
        g.settle(p,base-2,base);assert(!g.locked && p[base-1]==52);
    }
    dv_resync(d);
    assert(!g.locked);
}

int main(int argc,char **argv) {
    assert(argc==2);
    const char *why=nullptr;
    const U id=test_fingerprint(argv[1]);
    std::vector<U> pool(sizeof(FastMemory)/4+2,0x1234abcd);
    Digivice *d=dv_open_fast(argv[1],id,&why,&pool[1],sizeof(FastMemory));
    Digivice *ref=dv_open_fast(argv[1],id,&why,&pool[1],sizeof(FastMemory)-1);
    assert(d && ref && dv_fast_memory(d) && !dv_fast_memory(ref));
    assert(d->ram==d->fast->ram && d->pixels==d->fast->pixels);
    assert(dv_stats(d).dma_kib==4 && !(uintptr_t(d->staging)&63));
    assert(d->staging>=d->fast->card &&
           d->staging+4096<=d->fast->card+sizeof(d->fast->card));
    B *dma=d->staging;
    clocks(d);
    H *ram=d->ram;
    for(bool link:{true,false}) {
        dv_radio_memory(d,link);
        assert(d->staging==dma && dv_stats(d).dma_kib==4);
        U base=link?0x150000u:0x1ffe000u;
        assert(!memcmp(d->page(base),ref->page(base),PAGE));
        assert(d->ram==ram && d->cpu.m_ram==ram && d->accelerated()!=link);
    }
    dv_restart(d);
    auto &a=*d->cpu.m_core,&b=*ref->cpu.m_core;
    const auto &t=d->draw;
    std::mt19937 rng(720);
    for(U ip:{t.turn_emit,t.turn_tile,t.turn_begin,t.turn_xy,t.lookup,
              t.turn_init,t.turn_effect,t.turn_end,0x5ebd6u,0x5eca3u,0x5ecf3u}) {
        if(d->model!=DV_ARK && (!ip || ip>=0x50000))continue;
        assert(ip);
        U executed=0,declined=0;
        const bool native=ip==t.turn_emit || ip==t.turn_tile || ip==t.turn_begin ||
                          ip==t.turn_xy || ip==t.lookup;
        if(native)assert(t.has_bp(ip));
        for(U trial=0;trial<3000;trial++) {
            const U base=0x2400;
            H *p=ram+base;
            for(int j=-12;j<64;j++)p[j]=H(rng());
            for(int j=0;j<32;j++)ram[base+100+j]=H(rng());
            U first=d->model==DV_D3?0xff1:d->model==DV_25?0x1244:0xffc;
            for(int j=0;j<32;j++)ram[first+j]=H(rng());
            ram[first+21]=trial%7?trial%128:H(rng());
            p[0]=0x9800+(rng()%512);p[1]=rng()%5;p[4]=H(rng());
            p[16]=0x1024;p[17]=0;p[18]=0x1218;p[19]=0;
            p[51]=base+100;p[52]=0;
            U *r=a.m_r;
            for(int j=1;j<=4;j++)r[j]=H(rng());
            r[0]=base-1;r[5]=base;
            r[6]=(rng()&0xffc0)|(ip>>16);r[7]=H(ip);
            a.m_sb=rng()&15;a.m_enable_irq=rng()&1;a.m_irq=false;
            U budget=1+rng()%490;
            if(ip==t.lookup) {
                p[17]=0x500;p[18]=0;p[19]=rng()%3;
                ram[0x50e]=12;ram[0x510]=0x800;ram[0x511]=0;
                p[2]=rng()%14;p[3]=0;
                for(int i=0;i<12;i++){
                    ram[0x802+148*i]=rng()&1;
                    ram[0x807+148*i]=rng()%4;
                }
            }
            if(native && !(trial%31))r[5]=RAM-1;
            if(ip==t.turn_init)budget=21;
            if(ip==t.turn_end)budget=14;
            if(ip==t.turn_effect)budget=136;
            if(ip>=0x50000) {
                r[1]=0x180;r[2]=0x9200+(rng()%64);r[3]=1+rng()%64;
                r[6]=(r[6]&1023)|((rng()%3)<<10);
                budget=4*(1+rng()%r[3]);
            }
            b=a;
            memcpy(ref->ram,ram,2*RAM);
            memcpy(ref->state->regs,d->state->regs,sizeof d->state->regs);
            d->pc=ref->pc=ip;
            U n=native?d->native_bp(ip,r[6],d->word(ip),budget):budget-d->local_run(budget);
            assert(n<=budget && (!native || trial%31 || !n));
            for(U j=0;j<n;j++) {
                ref->pc=ref->cpu.pc();
                H word=ref->word(ref->pc);
                ref->cpu.add_lpc(1);b.m_icount=100;ref->cpu.execute_one(word);
            }
            assert(!d->io_error && !ref->io_error);
            if(ref->pc!=d->pc || memcmp(&a,&b,sizeof a) || memcmp(ram,ref->ram,2*RAM)) {
                fprintf(stderr,"at %x trial %u n %u pc %x/%x sb %x/%x cost %d/%d\n",ip,trial,n,d->pc,ref->pc,a.m_sb,b.m_sb,a.m_icount,b.m_icount);
                for(int j=0;j<8;j++)if(r[j]!=b.m_r[j])fprintf(stderr,"R%d %x/%x\n",j,r[j],b.m_r[j]);
                for(U j=0;j<RAM;j++)if(ram[j]!=ref->ram[j])fprintf(stderr,"mem[%x] %x/%x\n",j,ram[j],ref->ram[j]);
                abort();
            }
            assert(!memcmp(d->state->regs,ref->state->regs,sizeof d->state->regs));
            if(n)++executed;else ++declined;
        }
        assert(executed && (!native || declined));
        printf("%05x %u matched, %u unchanged fallbacks\n",ip,executed,declined);
    }
    dv_close(d);dv_close(ref);
    assert(pool.front()==0x1234abcd && pool.back()==0x1234abcd);
}
