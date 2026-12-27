// SPDX-License-Identifier: GPL-3.0-or-later
// g++ -std=c++20 -O2 -Wno-subobject-linkage -Icomponents/dmc -Icomponents/dmc/compat tests/digivice_r49.cpp components/dmc/isa/unsp_amalgam.cpp -o /tmp/dvr49
// /tmp/dvr49 your-unlocked-red.bin
// Use the ordinary unSP decoder as the oracle, including the final
// instruction, all temporary writes, the complete RAM and device registers.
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
    std::mt19937 rng(490);
    for(U ip:{op.ark_fill,op.ark_search,op.window,op.axes,op.bank[0],
              op.bank[1],op.bank[2],op.palette_row,op.div16,op.history,
              op.magnitude,op.length,op.attributes,op.channels[0],op.channels[1]}) {
        assert(ip && op.has_bp(ip));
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
            if(ip==op.ark_fill) {
                p[5]=trial%2?0x180:bp+10;p[6]=0;p[8]=1+rng()%64;p[9]=0;
                switch(trial%20) {
                case 0:p[5]=bp-1;reject=true;break;
                case 1:p[6]=1;reject=true;break;
                case 2:p[8]=0;reject=true;break;
                case 3:p[5]=RAM-1;p[8]=2;reject=true;break;
                case 4:p[5]=0x7072;reject=true;break;
                case 5:d->dac[1].request=true;reject=true;break;
                case 6:d->irq=true;reject=true;break;
                case 7:d->audio_sp=bp-1;reject=true;break;
                case 8:budget=68;reject=true;break;
                case 9:budget=69;p[5]=RAM-p[8];break;
                case 10:p[9]=1;reject=true;break;
                }
            } else if(ip==op.ark_search) {
                r[3]=6;r[4]=0xf617;
                U lo=trial%3?0:rng()%1024,hi=trial%3?1024:lo+1+rng()%(1024-lo);
                p[2]=lo;p[4]=hi;p[6]=(lo+hi)/2;p[3]=p[5]=p[7]=0;
                U n=trial%5==1?p[6]:lo+rng()%(hi-lo+1);
                U addr=0x6f617+n*2;
                p[0]=d->word(addr);p[1]=d->word(addr+1);
                if(trial%4==2)p[0]=rng();
                if(trial%4==3)p[1]=rng()%48;
                switch(trial%20) {
                case 0:p[4]=1025;reject=true;break;
                case 1:budget=21;break;
                case 2:r[3]=7;reject=true;break;
                case 3:p[7]=1;reject=true;break;
                case 4:budget=20;reject=true;break;
                case 5:p[2]=p[4]=p[6]=1024;break;
                case 6:p[2]=p[4]=p[6]=0;break;
                }
            } else if(ip==op.window || ip==op.axes) {
                p[0]=0x180;p[1]=0;p[2]=rng()%101;
                H *m=d->ram+p[0];
                m[52]=trial%2?50:rng()%50;
                if(trial%3)for(U j=0;j<3;j++) {
                    U value=U(int16_t(rng()));
                    d->put_pair(p+46+2*j,value);
                }
                if(ip==op.axes)budget=trial%4==0?866:867+rng()%2800;
                if(trial%9==0){p[0]=bp-2;reject=true;}
                if(trial%9==1){p[1]=1;reject=true;}
                if(trial%9==2 && ip==op.axes) {
                    p[2]=1;d->put_pair(p+50,0x80000000u+U(int16_t(m[53])));reject=true;
                }
            } else if(ip==op.magnitude) {
                r[0]=bp-3;
                if(trial%10==1){r[0]=bp-1;reject=true;}
            } else if(ip==op.history) {
                p[20]=0x180;p[21]=0;
                H *m=d->ram+0x180;
                m[26]=(rng()%12)<<8|(rng()&255);m[27]=(rng()&0xff00)|(rng()%3);
                budget=trial%13?1124+rng()%1000:1123;
                if(trial%2)d->put_pair(m+35,rng()%5000);
                if(trial%9==0){m[26]=12<<8;reject=true;}
                if(trial%9==1){p[21]=1;reject=true;}
            } else if(ip==op.length || ip==op.attributes) {
                p[50]=0x180;p[51]=0;
                H *m=d->ram+0x180;
                for(U i=116;i<126;i++)m[i]=trial%3?H(rng()):0;
                if(trial%7==0)m[116]=m[117]=256;
                if(trial%13==0){p[51]=1;reject=true;}
                if(trial%13==1){p[50]=bp-4;reject=true;}
            } else if(ip==op.channels[0] || ip==op.channels[1]) {
                const bool raised=ip==op.channels[0];
                r[0]=bp-5;r[5]=bp+(raised?76:0);
                H *src=p+(raised?76:33);
                src[0]=0x180;src[1]=0;
                for(int j=0;j<112;j++)d->ram[0x180+j]=rng();
                for(int k:{14,33,52,67,82,97})d->ram[0x180+k]=rng()%8==0?1:0;
                budget=trial%2?1200:rng()%1024;
                if(trial%13==0){src[0]=bp-48;reject=true;}
                if(trial%13==1){src[1]=1;reject=true;}
            } else if(ip==op.palette_row) {
                p[1]=0x180;p[2]=0;p[3]=rng()%16;p[4]=0x181;p[5]=0;
                if(trial%11==0){p[5]=1;reject=true;}
                if(trial%11==1){p[4]=bp;reject=true;}
            } else if(ip==op.div16) {
                p[6]=rng()&32767;p[7]=1+rng()%32767;
                if(trial%4==0){p[6]=rng()%17;p[7]=16;}
                if(trial%4==1){p[6]=rng()%500;p[7]=100;}
                if(trial%10==0){p[7]=0;reject=true;}
                if(trial%10==1){p[6]|=0x8000;reject=true;}
            } else {
                U src=ip==op.bank[0]?3:ip==op.bank[1]?6:64;
                U arg=ip==op.bank[0]?9:ip==op.bank[1]?25:0;
                p[src]=1+rng()%0x1fff;p[src+1]=0;
                p[arg]=trial%2;
                if(trial%15==0){p[arg]=2;reject=true;}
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
