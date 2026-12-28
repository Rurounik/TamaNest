// SPDX-License-Identifier: GPL-3.0-or-later
// g++ -std=c++20 -O2 -Wno-subobject-linkage -Icomponents/dmc -Icomponents/dmc/compat tests/digivice_r48.cpp components/dmc/isa/unsp_amalgam.cpp -o /tmp/dvr48
// /tmp/dvr48 your-unlocked-red.bin
// No game data is included. Compare each new span against unSP single
// stepping, including all stack scratch space and the last instruction.
#include "digivice.cpp"
#include <cassert>
#include <random>

int main(int argc,char **argv) {
    assert(argc==2);
    const char *why=nullptr;
    auto d=dv_open(argv[1],ARK,&why),ref=dv_open(argv[1],ARK,&why);
    assert(d && ref && d->edition==0x25139b43);
    auto &a=*d->cpu.m_core,&b=*ref->cpu.m_core;
    const auto &op=d->draw;
    U sites[]={op.ark_alloc,op.ark_desc,op.ark_map,op.ark_xy,op.ark_pose,
               op.copy12[0],op.copy12[1],op.ark_zero,op.ark_obj,op.ark_scale,
               op.walk[0],op.walk[1],op.walk[2]};
    std::mt19937 rng(480);
    for(U ip:sites) {
        assert(ip && (op.has_bp(ip)));
        U checked=0,refused=0;
        for(U trial=0;trial<5000;trial++) {
            const U bp=0x2100;
            H *p=d->ram+bp;
            for(int j=-32;j<104;j++)p[j]=rng();
            for(int j=0;j<80;j++)d->ram[0x180+j]=rng();
            U *r=a.m_r;
            for(int j=1;j<=4;j++)r[j]=H(rng());
            r[0]=bp-1;r[5]=bp;
            r[6]=(rng()&0xffc0)|(ip>>16);r[7]=H(ip);
            a.m_sb=rng()&15;
            U budget=rng()%630;
            if(ip==op.walk[0] || ip==op.walk[1] || ip==op.walk[2]) {
                p[48]=0x180;p[49]=0;p[0]=rng()%16;p[1]=0;
                d->ram[0x18e]=1+rng()%32;d->ram[0x190]=0x200;d->ram[0x191]=0;
                d->ram[0x202+148*p[0]]=rng();
            } else if(ip==op.ark_alloc) {
                p[0]=rng()&1;p[1]=1+rng()%16;p[2]=0x180;
                p[3]=0;p[4]=rng()%p[1];
                if(trial%3==0)d->ram[0x180]=0xffff;
                if(trial%13==0)p[2]=bp+1;
            } else if(ip==op.ark_zero) {
                d->ram[0x1348]=trial%13?0x180:0x1348;
                d->ram[0x1349]=0;p[0]=rng()%32;
            } else if(ip==op.ark_obj) {
                p[38]=trial%13?bp+50:bp;p[39]=0;
                const U ptr=0x9000+rng()%0x60000;
                p[0]=H(ptr);p[1]=ptr>>16;
            } else if(ip==op.ark_scale) {
                H *sp=p+3;
                sp[1]=0x81;sp[2]=0x5678;
                for(U j=3;j<=10;j++)sp[j]=0;
                sp[3+rng()%4]=rng();sp[7+rng()%4]=rng();
                if(trial%5){sp[6]&=32767;sp[10]&=32767;}
                budget=119;
            } else {
                H *src=p+(ip==op.ark_desc?8:ip==op.ark_map?52:0);
                H *dst=src+(ip==op.ark_desc?3:2);
                const U base=trial%3==0?0x6ff00:trial%3==1?0x180:bp+88;
                src[0]=H(base);src[1]=base>>16;
                dst[0]=0x180+rng()%4;dst[1]=0;
                dst[2]=rng()%4;dst[3]=0;dst[4]=1+rng()%12;dst[5]=0;
                if(trial%13==0)dst[0]=U(src-d->ram);
            }
            b=a;memcpy(ref->ram,d->ram,2*RAM);
            U n=d->native_bp(ip,r[6],d->word(ip),budget);
            assert(n<=budget);
            for(U j=0;j<n;j++) {
                ref->pc=ref->cpu.pc();
                H word=ref->word(ref->pc);
                ref->cpu.add_lpc(1);b.m_icount=100;ref->cpu.execute_one(word);
            }
            assert(!memcmp(&a,&b,sizeof a));
            assert(!memcmp(d->ram,ref->ram,2*RAM));
            if(n){assert(ref->pc==d->pc);++checked;}else ++refused;
        }
        assert(checked && refused);
        printf("%05x: %u matched, %u unchanged fallbacks\n",ip,checked,refused);
    }
    dv_close(d);dv_close(ref);
}
