// SPDX-License-Identifier: GPL-3.0-or-later
// g++ -std=c++20 -O2 -Wno-subobject-linkage -Icomponents/dmc -Icomponents/dmc/compat tests/digivice_r71.cpp components/dmc/isa/unsp_amalgam.cpp -o /tmp/dvr71
// /tmp/dvr71 your-digivice.bin
// Use the ordinary unSP decoder as the oracle, including the final
// instruction, all temporary writes, the complete RAM and device registers.
#include "digivice.cpp"
#include "digivice_test_rom.h"
#include <cassert>
#include <random>
#include <vector>

int main(int argc,char **argv) {
    assert(argc==2);
    const char *why=nullptr;
    auto d=dv_open(argv[1],test_fingerprint(argv[1]),&why),ref=dv_open(argv[1],test_fingerprint(argv[1]),&why);
    assert(d && ref);
    auto &a=*d->cpu.m_core,&b=*ref->cpu.m_core;
    assert(d->draw.root_step && (d->model==DV_25 || d->draw.actor));
    const auto &op=d->draw;
    // Read through the small DMA fallback across page boundaries.
    std::vector<B> expect(3*PAGE+17),actual(expect.size());
    for(U size:{PAGE,PAGE/2,PAGE/4}) {
        assert(!fseek(d->file,PAGE,SEEK_SET));
        assert(fread(expect.data(),1,expect.size(),d->file)==expect.size());
        assert(!fseek(d->file,PAGE,SEEK_SET));
        d->staging_bytes=size;d->staging=static_cast<B *>(malloc(size));
        assert(d->staging && d->read_file(actual.data(),actual.size()));
        assert(expect==actual);
        free(d->staging);d->staging=nullptr;
    }
    std::mt19937 rng(710);
    // Exercise the arithmetic fallback without any memoized loop hits.
    d->math_loop=0;
    for(U ip:{op.actor,op.root_step}) {
        if(!ip)continue;
        assert(op.has_bp(ip));
        U checked=0,refused=0;
        for(U trial=0;trial<12000;trial++) {
            const U bp=0x2100;
            H *p=d->ram+bp;
            for(int j=-40;j<104;j++)p[j]=rng();
            for(U j=0;j<80;j++)d->ram[0x180+j]=rng();
            for(U j=0x7a80;j<0x7ac0;j++)d->reg(j)=rng();
            U *r=a.m_r;
            for(int j=1;j<=4;j++)r[j]=H(rng());
            r[0]=bp-1;r[5]=bp;
            r[6]=(rng()&0xffc0)|(ip>>16);r[7]=H(ip);
            a.m_sb=rng()&15;a.m_pri=rng()&15;a.m_enable_irq=rng()&1;
            d->dac[0].request=d->dac[1].request=d->irq=false;
            d->audio_sp=0;
            U budget=1+rng()%960;
            bool reject=false;

            if(ip==op.actor) {
                p[23]=0x180;p[24]=0;
                p[0]=rng()%35;p[1]=0;
                auto list=d->ram+0x180;
                list[19]=35;list[20]=0;list[25]=0x800;list[26]=0;
                if(trial%5==0)p[0]=list[19];
                if(trial%7==0)p[23]=bp-8;
                if(trial%11==0)list[20]=1;
                if(trial%13==0)list[25]=RAM-1;
                if(p[0]<35 && list[25]==0x800)d->ram[0x802+147*p[0]]=rng();
            } else {
                d->put_pair(p,trial&1?rng()%65536:rng()>>1);
                d->put_pair(p+12,rng()>>1);
                if(trial%3==0){p[13]=0;p[1]=0;}
                if(trial%7==0)p[1]=0x8000;
                if(trial%11==0)p[13]=0xffff;
                if(trial%13==0)p[0]=p[1]=0;
                if(trial%17==0)p[12]=p[13]=0;
            }
            if(trial%37==0){r[5]=RAM-1;reject=true;}
            b=a;memcpy(ref->ram,d->ram,2*RAM);
            memcpy(ref->state->regs,d->state->regs,sizeof d->state->regs);
            d->pc=ref->pc=ip;
            U n=d->native_bp(ip,r[6],d->word(ip),budget);
            assert(n<=budget && (!reject || !n));
            for(U j=0;j<n;j++) {
                ref->pc=ref->cpu.pc();
                H word=ref->word(ref->pc);
                ref->cpu.add_lpc(1);b.m_icount=100;ref->cpu.execute_one(word);
            }
            assert(!d->io_error && !ref->io_error);
            assert(ref->pc==d->pc && !memcmp(&a,&b,sizeof a));
            assert(!memcmp(d->ram,ref->ram,2*RAM));
            assert(!memcmp(d->state->regs,ref->state->regs,sizeof d->state->regs));
            if(n)++checked;else ++refused;
        }
        assert(checked && refused);
        printf("%05x: %u matched, %u unchanged fallbacks\n",ip,checked,refused);
    }
    dv_close(d);dv_close(ref);
}
