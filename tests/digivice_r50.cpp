// SPDX-License-Identifier: GPL-3.0-or-later
// g++ -std=c++20 -O2 -Wno-subobject-linkage -Icomponents/dmc -Icomponents/dmc/compat tests/digivice_r50.cpp components/dmc/isa/unsp_amalgam.cpp -o /tmp/dvr50
// /tmp/dvr50 your-digivice.bin
// Compare accelerated spans against the independent single-step interpreter.
#include "digivice.cpp"
#include "digivice_test_rom.h"
#include <cassert>
#include <random>
int main(int argc,char **argv) {
    assert(argc==2);
    const char *why=nullptr;
    U id=test_fingerprint(argv[1]);
    auto d=dv_open(argv[1],id,&why),ref=dv_open(argv[1],id,&why);
    assert(d && ref);
    auto &a=*d->cpu.m_core,&b=*ref->cpu.m_core;
    auto &op=d->draw;
    std::mt19937 rng(500);
    for(U ip:{d->model==DV_25?op.begin[3]:op.begin[0],op.begin[1],op.begin[2],op.child,op.origin,op.angle,
              op.angle_result,op.skip_fade,op.shade,op.transform_args[0],
              op.transform_args[1],op.transform_args[2],op.init_args,op.init_flags,
              op.dimensions}) {
        if(!ip){assert(d->model!=DV_ARK);continue;}
        bool enter=ip==op.begin[0] || ip==op.begin[1] || ip==op.begin[2] || ip==op.begin[3];
        assert(ip && (enter || op.has_bp(ip)));
        U checked=0,refused=0;
        for(U trial=0;trial<12000;trial++) {
            U bp=0x2100;
            H *p=d->ram+bp,*mem=d->ram;
            for(int j=-60;j<68;j++)p[j]=rng();
            for(int j=0x180;j<0x300;j++)mem[j]=rng();
            U *r=a.m_r;
            for(int j=1;j<=4;j++)r[j]=H(rng());
            r[0]=bp-1;r[5]=bp;
            r[6]=(rng()&0xffc0)|(ip>>16);r[7]=H(ip);
            a.m_sb=rng()&15;a.m_pri=rng()&15;a.m_enable_irq=rng()&1;
            d->audio_sp=0;
            U budget=1+rng()%160;
            bool reject=false;
            if(enter) {
                r[0]=bp;r[5]=0x2134;
                mem[d->model==DV_25?0x1244:d->model==DV_D3?0xff1:0xffc]=rng();p[3]=rng()%2;
                if(ip==op.begin[3])d->put_pair(p+3,0x180);
                if(trial%13==0){r[0]=0x1002;reject=true;}
            } else if(ip==op.child) {
                p[11]=0x180;p[12]=0;p[0]=rng()%5;p[1]=0;
                mem[0x18f]=rng()%7;
                mem[0x192]=0x200;mem[0x193]=0;
                d->put_pair(mem+0x200+2*p[0],trial%2?0x284:0x10000+rng()%0x20000);
                if(trial%15==0){p[11]=H(bp-8);reject=true;}
                if(trial%15==1){p[12]=1;reject=true;}
            } else if(ip==op.dimensions) {
                p[51]=0x180;p[52]=0;
                d->put_pair(mem+0x180,trial%2?0x280:0x10000+rng()%0x20000);
                if(trial%12==0){p[51]=H(bp+3);reject=true;}
            } else if(ip==op.init_args || ip==op.init_flags) {
                p[7]=0x180;p[8]=0;p[10]=trial%2;
                if(trial%14==0 && ip==op.init_flags){p[7]=bp-10;reject=true;}
            } else if(ip==op.transform_args[0] || ip==op.transform_args[1] || ip==op.transform_args[2]) {
                r[0]=bp-(ip==op.transform_args[0]?7:5);
                p[d->model==DV_25?29:33]=0x180;p[d->model==DV_25?30:34]=0;
                if(trial%14==0){p[d->model==DV_25?30:34]=1;reject=true;}
            } else if(ip==op.origin) {
                p[d->model==DV_25?29:33]=0x180;p[d->model==DV_25?30:34]=0;
                if(trial%15==0){p[d->model==DV_25?29:33]=H(bp-117);reject=true;}
            } else if(ip==op.angle) {
                p[41]=0;p[43]=1+rng()%32767;
                if(trial%12==0){p[43]=0;reject=true;}
            } else if(ip==op.angle_result) {
                r[3]=r[4]=0;r[2]%=32767;
                if(trial%20==0){r[2]=0x8000;reject=true;}
            } else if(ip==op.skip_fade) {
                p[4]=0x180;p[5]=0;
                mem[d->model==DV_D3?0xff5:d->model==DV_25?0x1248:0x1000]=rng()%2048;
                if(trial%15==0){p[5]=1;reject=true;}
            } else if(ip==op.shade) {
                p[8]=0x180;p[9]=0;p[10]=rng()%21;p[48]=rng()%33;
                budget=1+rng()%1310;
                if(trial%14==0){p[8]=H(bp+1);reject=true;}
            }
            if(!enter && trial%37==0){r[5]=RAM-1;reject=true;}
            b=a;memcpy(ref->ram,d->ram,2*RAM);
            memcpy(ref->state->regs,d->state->regs,sizeof d->state->regs);
            d->pc=ref->pc=ip;
            U n=0;
            if(enter) {
                U to=ip,sr=r[6];int cost=0;
                if(budget>=39)n=d->ark_begin(r,d->ram,sr,a.m_sb,
                    reinterpret_cast<const H *>(d->boot),to,d->pc,cost,budget);
                if(n){r[6]=(sr&0xffc0)|(to>>16);r[7]=H(to);a.m_icount=100-cost;}
            } else n=d->native_bp(ip,r[6],d->word(ip),budget);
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
    // Synthetic opcodes live only in the test instances. Exercise every
    // possible instruction boundary, including truncated spans.
    constexpr U at=0x30000;
    H *q=reinterpret_cast<H *>(d->boot)+(at-BOOT);
    H *qref=reinterpret_cast<H *>(ref->boot)+(at-BOOT);
    for(U kind=0;kind<7;kind++) {
        for(U trial=0;trial<12000;trial++) {
            U *r=a.m_r;
            for(int j=0;j<5;j++)r[j]=H(rng());
            r[5]=0x2100;r[6]=(rng()&0xffc0)|(at>>16);r[7]=H(at);
            a.m_sb=rng()&15;
            U k=rng()%63;
            d->ram[r[5]+k]=trial%2?H(rng()):H(rng()&63);
            U len=0;
            if(kind==0) {
                q[0]=0x9800|k;q[1]=0x4840|(rng()&63);
                q[2]=((rng()%15)<<12)|0xe00|(rng()&127);
                if(q[2]==0xee41)q[2]=0x0e41;
                len=3;
            } else if(kind==1) {
                q[0]=0xd600|k;q[1]=q[0]+513;len=2;
            } else if(kind>=3) {
                // Far loads with immediate offsets, pair outputs and a
                // temporarily raised BP. Vary alignment and stack overlap.
                U sp=r[0]=trial%4?0x20c0:0x2100;
                H pairArg[]={0x9600,0x9801,0x070b,5,0x1840,0x0508,1,0xd6d2,0xd8c2};
                H pairLoad[]={0x9600,0x9801,0x070b,5,0x1840,0xf02c,0x94f3,0x98e3};
                H swapped[]={0x9800,0x9601,0x090c,5,0x1640,0xf02b,0x96f4,0x98e4};
                H raised[]={0x0b0d,96,0x9800,0x9601,0x2b0d,96,0x090c,5,0x1640,0xf02b,0xd2f4,0xd4e4};
                U base=kind==6?r[5]+96:r[5];
                d->put_pair(d->ram+base,trial%3?0x160:sp-5);
                d->ram[0x165]=H(rng());d->ram[0x166]=H(rng());
                const H *sequence=kind==3?pairArg:kind==4?pairLoad:kind==5?swapped:raised;
                U words=kind==3?9:kind==6?12:8;
                memcpy(q,sequence,words*sizeof(H));
                len=kind==6?9:7;
                memcpy(qref,q,words*sizeof(H));
            } else {
                U dst=rng()%6,src=rng()%6;
                q[0]=0x9138|(dst<<9)|src;
                q[1]=q[2]=q[3]=0x9138|(dst<<9)|dst;
                len=4;
            }
            memcpy(qref,q,len*sizeof *q);
            b=a;memcpy(ref->ram,d->ram,2*RAM);
            d->pc=ref->pc=at;
            U n=trial%2?len:1+rng()%len;
            assert(!d->local_run(n));
            for(U j=0;j<n;j++) {
                ref->pc=ref->cpu.pc();
                H word=ref->word(ref->pc);
                ref->cpu.add_lpc(1);b.m_icount=100;ref->cpu.execute_one(word);
            }
            assert(!d->io_error && !ref->io_error);
            assert(ref->pc==d->pc && !memcmp(&a,&b,sizeof a));
            assert(!memcmp(d->ram,ref->ram,2*RAM));
            assert(!memcmp(d->state->regs,ref->state->regs,sizeof d->state->regs));
        }
        printf("opcode group %u: 12000 matched\n",kind);
    }
    dv_close(d);dv_close(ref);
}
