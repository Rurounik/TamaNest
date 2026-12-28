// SPDX-License-Identifier: GPL-3.0-or-later
// g++ -std=c++20 -O2 -Wno-subobject-linkage -Icomponents/dmc -Icomponents/dmc/compat tests/digivice_r52.cpp components/dmc/isa/unsp_amalgam.cpp -o /tmp/dvr52
// /tmp/dvr52 your-digivice.bin
#include "digivice.cpp"
#include <cassert>
#include "digivice_test_rom.h"
#include <random>

static void opcodes(Digivice *d,Digivice *ref,std::mt19937 &rng) {
    // Generated short instruction streams. At every possible cutoff,
    // compare the whole CPU, including flags, last cost, PC and RAM.
    auto &a=*d->cpu.m_core,&b=*ref->cpu.m_core;
    constexpr U at=0x30000;
    H *q=reinterpret_cast<H *>(d->boot)+(at-BOOT);
    H *qref=reinterpret_cast<H *>(ref->boot)+(at-BOOT);
    for(unsigned k=0;k<23;k++)for(unsigned trial=0;trial<10000;trial++) {
        U *r=a.m_r;
        for(int j=1;j<=4;j++)r[j]=H(rng());
        r[5]=0x2000;r[6]=(rng()&0xffc0)|(at>>16);r[7]=H(at);
        r[0]=r[5]-17+rng()%32;a.m_sb=rng()&15;
        for(U j=0;j<192;j++)d->ram[0x1fe0+j]=H(rng());
        unsigned reg=rng()%64,off=rng()%64;
        H br=H(((rng()%14)<<12)|0xe00|(rng()%128));
        unsigned slots=0;
        auto program=[&](unsigned n,std::initializer_list<H> insns) {
            std::copy(insns.begin(),insns.end(),q);
            slots=n;
        };
        switch(k) {
        case 0:case 1: {
            unsigned src=(trial&1)?0x2040+trial%28:BOOT+trial%511;
            d->ram[0x2000]=src;d->ram[0x2001]=0;
            if(k)program(7,{0x9800,0x9601,H(0x0840|off),0x1640,0xf02b,0x96f4,0x98e4});
            else program(5,{0x9800,0x9601,0xf02b,0x96f4,0x98e4});
            break;
        }
        case 2:program(3,{H(0x9800|reg),0x490c,H(rng()),br});break;
        case 3:program(2,{H(0x0040|off),0x9898});break;
        case 4:case 5:
            r[3]=r[0];r[4]=H(rng())&0xffc0;
            if(k==4)program(2,{0xf02c,0xd4e3});
            else program(3,{0xf02c,0xd2f3,0xd4e3});
            break;
        case 6:program(2,{0x0908,H(off),0xd6c4});break;
        case 7:program(3,{0x0908,H(off),0xd4d4,0xd6c4});break;
        case 8:program(3,{H(0xb840|off),0x4840,br});break;
        case 9:program(4,{0x0b0d,H(off),0x9600,0x9801,0x2b0d,H(off)});break;
        // R53 input sequences. Include overlapping copies, register
        // comparisons, stack return pairs and both local address spaces.
        case 10:
            program(4,{H(0x9800|reg),H(0xd800|off),H(0x9800|off),H(0xd800|reg)});
            break;
        case 11:program(3,{H(0x9800|reg),0x4704,br});break;
        case 12:program(2,{H(0x9840|off),H(0xd800|reg)});break;
        case 13:
            reg%=63;
            program(3,{H(0x0040|off),H(0xd200|reg),H(0xd400|(reg+1))});
            break;
        // R71. Exercise both RAM and ROM windows and every slice cutoff.
        case 16:case 17: {
            r[3]=trial&1?0x2030:BOOT+trial%1024;r[4]=0;
            program(3,{0xf02c,0x94f3,H(k==16?0x96e3:0x98e3)});
            break;
        }
        case 18:
            reg%=63;
            program(4,{0x9640,0x9840,H(0xd600+reg),H(0xd801+reg)});
            break;
        case 19:case 20:case 21: {
            U ptr=trial&1?0x2020:BOOT+trial%0x50000;
            if(k==21 && H(ptr)==65535)--ptr;
            program(k==21?4:3,{H(0xfe00|(ptr>>16)),0x990c,H(ptr),
                H(k==21?0x96f4:k==20?0x92e4:0x98e4),0x98e4});
            break;
        }
        case 22:program(5,{0xf165,0xf165,0xf165,0xf165,0xf165});break;
        case 14:case 15:
            d->ram[0x2000]=(trial&1)?0x2020:BOOT+trial%1024;
            d->ram[0x2001]=0;
            if(k==14)program(6,{0x9400,0x9601,H(0x0440|off),0x1640,0xf02b,0x96e2});
            else program(4,{0x9600,0x9801,0xf02c,0x98e3});
            break;
        }
        std::fill(q+7,q+12,H(0));
        memcpy(qref,q,12*sizeof(H));
        b=a;memcpy(ref->ram,d->ram,2*RAM);
        d->pc=ref->pc=at;
        U n=trial&2?slots:1+rng()%slots;
        // 9803 D806 belongs to the hardware-delay hook. Stop *before*
        // the pair, also if it follows a fusible local copy.
        unsigned left=d->local_run(n);
        if(k==10 && q[0]==0x9803 && q[1]==0xd806)assert(left==n);
        else if(k==10 && n>2 && q[2]==0x9803 && q[3]==0xd806)assert(left==n-2);
        else assert(!left);
        n-=left;
        for(U j=0;j<n;j++) {
            ref->pc=ref->cpu.pc();
            H word=ref->word(ref->pc);
            ref->cpu.add_lpc(1);b.m_icount=100;ref->cpu.execute_one(word);
        }
        if(ref->pc!=d->pc || memcmp(&a,&b,sizeof a) || memcmp(d->ram,ref->ram,2*RAM)) {
            fprintf(stderr,"pattern %u trial %u length %u pc %x/%x flags %x/%x cost %d/%d\n",
                    k,trial,n,d->pc,ref->pc,a.m_r[6],b.m_r[6],a.m_icount,b.m_icount);
            abort();
        }
    }
    puts("230000 CPU comparisons passed");
}

static void samples(Digivice *d,std::mt19937 &rng) {
    for(U i=0;i<2;i++) {
        d->reg(0x78f0+8*i)=0x4000;
        auto &channel=d->dac[i];
        for(H &v:channel.samples)v=H(rng());
        for(U n=0;n<32768;n++) {
            U tail=rng()%2000,queued=rng()%1281,count=rng()%65;
            int actual[64],expected[64];
            for(U j=0;j<64;j++)actual[j]=expected[j]=int16_t(rng());
            int last=channel.last=int16_t(rng());
            channel.tail=tail;channel.head=tail+queued;
            U gaps=d->stream_gap[i]+(channel.head && count>queued?count-queued:0);
            for(U j=0;j<std::min(count,queued);j++,tail++) {
                int v=int16_t(channel.samples[(tail%1280)>>1]);
                expected[j]+=((tail&1)?2*v:v+last)/4;
                last=v;
            }
            d->add_stream(i,actual,count);
            assert(!memcmp(expected,actual,sizeof actual) && tail==channel.tail);
            assert(channel.last==last && gaps==d->stream_gap[i]);
        }
        channel.reset();
        d->reg(0x78f0+8*i)=0;
    }
    puts("65536 odd, even and wrapped PCM blocks passed");
}

static void rollovers(Digivice *d) {
    // Compare the predicted release against the timer subtraction in
    // the supplied program. Cover every start tick with a 200-tick wait
    // and also test random durations on both sides of the boundary.
    d->reset();
    assert(d->wrap_poll);
    auto &a=*d->cpu.m_core;
    std::mt19937 rng(52);
    for(unsigned trial=0;trial<300000;trial++) {
        H start=rng(),diff=rng();
        if(trial<65536){start=H(trial);diff=200;}
        H current=H(start+diff);
        U *r=a.m_r;
        constexpr U top=0x2400;
        U helper=d->hw.poll-31;
        r[0]=top-1;r[5]=top+6;r[6]=(rng()&0xffc0)|(helper>>16);r[7]=H(helper);
        d->ram[top]=0;d->ram[top+1]=0x1234;
        d->ram[top+2]=current;d->ram[top+3]=start;
        for(unsigned n=0;d->cpu.pc()!=0x1234;n++) {
            assert(n<32);
            d->pc=d->cpu.pc();H word=d->word(d->pc);
            d->cpu.add_lpc(1);a.m_icount=100;d->cpu.execute_one(word);
        }
        assert(r[1]==unsigned(diff)-(current<start));
        d->ram[100]=start;
        for(H t:{diff,H(diff-1),H(1+rng()%65534)}) {
            d->ram[105]=t;
            if(t!=65535)assert((diff>=d->poll_ticks(100))==(r[1]>=t));
            else assert(d->poll_ticks(100)==65535);
        }
    }
    puts("300000 ROM timer comparisons passed");
}

static void clocks(Digivice *d) {
    d->reset();
    auto &a=*d->cpu.m_core;
    a.m_r[5]=100;a.m_r[6]=d->hw.poll>>16;a.m_r[7]=H(d->hw.poll);
    d->reg(0x7a00)=0x2000;
    d->wait=true;d->ram[100]=65533;d->ram[0]=1;d->ram[105]=7;
    d->state->fraction=137;
    assert(d->wrap_poll && dv_work_us(d,6000)==863 && dv_wait_us(d)==863);
    d->wrap_poll=false;
    assert(dv_work_us(d,6000)==613);
    d->wrap_poll=true;
    d->reg(0x78f8)=0x4000;
    assert(dv_work_us(d,6000)==1000 && dv_wait_us(d)==1000);
    d->dac[1].us=19500;
    assert(dv_work_us(d,6000)==250);
    for(U pending=0;pending<=80000;pending+=13) {
        U step=dv_work_us(d,pending);
        assert(step<=dv_slice_us(d,pending) && step<=pending);
    }
    d->reg(0x78f8)=0;
    d->ram[105]=4;
    assert(dv_work_us(d,6000)==113);
    d->ram[105]=3;
    assert(dv_work_us(d,6000)==6000);
    d->ram[105]=7;
    d->wait=false;
    assert(dv_wait_us(d)==0);
    assert(dv_work_us(d,6000)==6000);
    puts("Clock wrap, fractional ticks and DAC boundaries passed");
}

int main(int argc,char **argv) {
    assert(argc==2);
    const char *why=nullptr;
    auto d=dv_open(argv[1],test_fingerprint(argv[1]),&why),ref=dv_open(argv[1],test_fingerprint(argv[1]),&why);
    assert(d && ref && d->wrap_poll);
    std::mt19937 rng(5200);
    opcodes(d,ref,rng);
    samples(d,rng);
    rollovers(d);
    clocks(d);
    dv_close(d);dv_close(ref);
}