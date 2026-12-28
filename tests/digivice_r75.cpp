// SPDX-License-Identifier: GPL-3.0-or-later
// Linux host. Use the same compiler options as digivice_r74.cpp.
#include "digivice.cpp"
#include "digivice_test_rom.h"
#include <cassert>
#include <random>

int main(int argc,char **argv) {
    assert(argc==2);
    const char *why;
    U id=test_fingerprint(argv[1]);
    auto d=dv_open(argv[1],id,&why),ref=dv_open(argv[1],id,&why);
    assert(d && ref && d->model!=DV_ARK);
    auto &a=*d->cpu.m_core,&b=*ref->cpu.m_core;
    const auto &op=d->draw;
    assert(op.upload && op.settle && op.glyph[0] && op.glyph[1] && op.advance);
    assert(d->model!=DV_25 || op.sum_words);
    std::mt19937 rng(750);
    for(U ip:{0x1efu,op.settle,op.glyph[0],op.glyph[1],op.advance,op.indices[0],op.indices[1],op.sum_words,op.ark_alloc,op.ark_zero,
              op.length,op.attributes,op.vector,op.opacity,op.descriptor}) {
        if(!ip)continue;
        U executed=0,declined=0;
        for(int i=0;i<2400;i++) {
            constexpr U bp=0x2400;
            auto mem=d->ram,p=mem+bp;
            for(int j=-30;j<50;j++)p[j]=H(rng());
            for(U j=0;j<120;j++)mem[0x511+j]=H(rng());
            U *r=a.m_r;
            for(U j=1;j<5;j++)r[j]=H(rng());
            r[0]=bp-1;r[5]=bp;r[6]=(rng()&0xffc0)|(ip>>16);r[7]=H(ip);
            a.m_sb=rng()&15;
            U budget=1+rng()%600;
            if(ip==0x1ef) {
                memcpy(mem+ip,d->boot+2*(op.upload-BOOT),56);
                r[2]=0x511;r[5]=1+rng()%64;
                d->reg(0x7b41)=0x12;
                d->reg(0x7b40)=H(rng());
                d->reg(0x7b48)=H(rng());
                d->state->rx=H(rng());
                d->state->address=0x1ffe000+(rng()&4095);
                if(!(i%7))mem[ip+rng()%28]^=1;
            } else if(ip==op.settle) {
                r[3]=1+rng()%128;
                budget=60*(1+rng()%r[3]);
            } else if(ip==op.sum_words) {
                p[1]=rng()%35;p[7]=rng()%80;
                d->put_pair(p+5,i%3?0x511:0x10000+rng()%0x24000);
            } else if(ip==op.indices[0] || ip==op.indices[1] || ip==op.advance) {
                U slot=ip==op.indices[1]?7:ip==op.advance?0:d->model==DV_25?16:15;
                d->put_pair(p+slot,i%4?0x511:0x10000+rng()%0x24000);
            } else if(ip==op.length || ip==op.attributes || ip==op.vector ||
                      ip==op.opacity || ip==op.descriptor) {
                d->put_pair(p+(ip==op.length || ip==op.attributes?49:54),0x511);
                if(ip==op.descriptor)r[0]=bp-5;
                for(U j=118;j<128;j++)mem[0x511+j]=i%4?rng():0;
            } else if(ip==op.ark_alloc) {
                p[0]=i%2;p[1]=16;p[2]=0x511;p[3]=0;p[4]=rng()%17;
            } else if(ip==op.ark_zero) {
                d->put_pair(mem+0x1336,0x511);p[0]=rng()%34;
            }
            if(i%17==0)r[5]=ip==op.settle?bp:RAM;
            if(ip==0x1ef && i%17==0)r[2]=RAM;
            memcpy(ref->state,d->state,sizeof(*ref->state));
            memcpy(ref->ram,d->ram,2*RAM);
            memcpy(ref->dirty,d->dirty,d->state->sectors*BLOCK);
            d->pc=ref->pc=ip;
            b=a;
            U used;
            if(ip==0x1ef)used=d->upload_pairs(budget);
            else if(ip==op.settle)used=budget-d->local_run(budget);
            else used=d->native_bp(ip,r[6],d->word(ip),budget);
            assert(used<=budget);
            if(ip==0x1ef && !(i%7))assert(!used);
            if(used)++executed;else ++declined;
            for(U j=0;j<used;j++) {
                ref->pc=ref->cpu.pc();
                H word=ref->read16(ref->pc);
                ref->cpu.add_lpc(1);b.m_icount=100;ref->cpu.execute_one(word);
            }
            if(d->pc!=ref->pc || memcmp(&a,&b,sizeof a) || memcmp(d->ram,ref->ram,2*RAM) ||
               memcmp(ref->state,d->state,sizeof(*ref->state)) ||
               memcmp(ref->dirty,d->dirty,d->state->sectors*BLOCK)) {
                fprintf(stderr,"%x trial %d used %u PC %x %x sb %x %x cost %d %d\n",ip,i,used,d->pc,ref->pc,a.m_sb,b.m_sb,a.m_icount,b.m_icount);
                for(int j=0;j<8;j++)fprintf(stderr,"r%d %x/%x ",j,a.m_r[j],b.m_r[j]);
                fprintf(stderr,"\n");
                for(int j=0;j<RAM;j++)if(d->ram[j]!=ref->ram[j])fprintf(stderr,"m%x %x/%x ",j,d->ram[j],ref->ram[j]);
                return 1;
            }
        }
        assert(executed);
        printf("%05x checked %u, fallback %u\n",ip,executed,declined);
    }
    dv_close(d);dv_close(ref);
}
