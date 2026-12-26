// SPDX-License-Identifier: GPL-3.0-or-later
// Local cartridge regression test. From the project root, run
// g++ -std=c++20 -O2 -Wno-subobject-linkage -Imain -Icomponents/dmc -Icomponents/dmc/compat tests/digivice_r29.cpp components/dmc/isa/unsp_amalgam.cpp -o /tmp/dvr29
// /tmp/dvr29 path/to/*.bin
// Include the implementation here so no test-only RAM access is shipped.
#include "digivice.cpp"
#include "digivice_motion.h"
#include <cassert>
#include <cmath>
#include <random>

static void instructions(Digivice *d)
{
    // Randomize the inputs and end the slice at arbitrary places inside
    // each of the two arithmetic loops, including quotient thresholds.
    std::mt19937 rng(29);
    auto &s=*d->cpu.m_core;
    assert(d->hw.divide);
    H *bp=d->ram+0x2000;
    for(unsigned i=0;i<4000;i++) {
        U ip=d->hw.divide-((i&1)?41:0);
        for(unsigned j=0;j<12;j++)bp[j]=rng();
        bp[11]=8;
        for(unsigned j=1;j<=4;j++)s.m_r[j]=H(rng());
        if(i&2)bp[10]=s.m_r[2];
        if(i&4)bp[9]=s.m_r[1];
        s.m_r[5]=0x2000;
        s.m_r[6]=(rng()&0xffc0)|(ip>>16);
        s.m_r[7]=H(ip);s.m_sb=rng()&15;
        auto original=s;
        H old[12],fast[12];
        memcpy(old,bp,sizeof old);
        unsigned budget=1+rng()%130;
        unsigned used=budget-d->local_run(budget);
        assert(used==budget);
        auto result=s;
        memcpy(fast,bp,sizeof fast);
        s=original;
        memcpy(bp,old,sizeof old);
        for(unsigned j=0;j<used;j++) {
            auto op=d->word(d->cpu.pc());
            d->cpu.add_lpc(1);
            s.m_icount=100;
            d->cpu.execute_one(op);
        }
        assert(!memcmp(&s,&result,sizeof s) && !memcmp(bp,fast,sizeof fast));
    }
    d->reset();
}

static void walk(Digivice *d)
{
    // Read-only observation of the step variable in each tested revision.
    const unsigned addr=d->model==DV_25?0x15a1:d->model==DV_ARK?0x135b:0x1349;
    int frame=0,triggers=0,complete=0;
    bool previous=false,tail=false;
    for(int it=0;it<100000 && frame<540;it++) {
        int key=frame>=100 && frame<=121 && frame%10<2 ? DV_OK:0;
        int result=dv_run(d,1000,key,4096);
        assert(result==DV_FRAME || result==DV_MORE || result==DV_WAIT);
        dv_audio(d,32,nullptr);
        if(result!=DV_FRAME)continue;
        frame++;
        if(previous) {
            assert(d->motion_byte==DV_FIFO*6);
            ++complete;
            previous=false;
        }
        if(frame<160 || frame%10)continue;
        bool walking=frame>=210 && frame<=500;
        int16_t xyz[DV_FIFO][3]={};
        for(int j=0;j<DV_FIFO;j++) {
            double t=j*6.283185307179586/double(DV_FIFO);
            xyz[j][0]=j%5-2;
            xyz[j][1]=walking?int(2000*std::sin(t+1)):0;
            xyz[j][2]=8192+(walking?int(2500*std::sin(t)):(j%7-3)*10);
        }
        if(frame<=210)assert(!d->ram[addr]);
        bool send=dv_moving(xyz,&tail);
        assert(send==(walking || frame==510));
        if(!send)continue;
        assert(dv_motion_live(d,xyz) && !dv_motion_live(d,xyz));
        memset(xyz,0,sizeof xyz); // must be owned by the core until consumed
        previous=true;
        ++triggers;
    }
    assert(frame==540 && triggers==31 && complete==triggers && d->ram[addr]>0);
    std::printf("%s, %d complete batches, %u steps\n",dv_title(d->model,d->edition),
                complete,unsigned(d->ram[addr]));
}
int main(int argc,char **argv)
{
    assert(argc>1);
    for(int i=1;i<argc;i++) {
        FILE *f=fopen(argv[i],"rb");
        static B first[65536];
        assert(f && fread(first,1,sizeof first,f)==sizeof first);
        fclose(f);
        const char *why=nullptr;
        auto d=dv_open(argv[i],fnv(first,sizeof first),&why);
        assert(d);
        instructions(d);
        walk(d);
        dv_close(d);
    }
}
