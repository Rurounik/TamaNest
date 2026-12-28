// SPDX-License-Identifier: GPL-3.0-or-later
// Host regression with locally supplied cartridges. From the project root
// g++ -std=c++20 -O2 -Wno-subobject-linkage -Icomponents/dmc -Icomponents/dmc/compat tests/digivice_r30.cpp components/dmc/isa/unsp_amalgam.cpp -o /tmp/dvr30
// /tmp/dvr30 path/to/*.bin
#include "digivice.cpp"
#include <cassert>
#include <random>

// Keep the word-sized stack side effects, flags, branch lengths and the
// end-of-slice instruction counter identical to individual unSP steps.
static void arithmetic(Digivice *d) {
    auto &s=*d->cpu.m_core;
    std::mt19937 rng(30);
    H *bp=d->ram+0x2000;
    assert(d->hw.shift64 && d->hw.mul64 && d->hw.div64);
    for(U addr:{d->hw.shift64,d->hw.mul64,d->hw.div64,d->hw.div64-0x17e}) {
        bool division=addr==d->hw.div64 || addr+0x17e==d->hw.div64;
        for(unsigned i=0;i<4000;i++) {
            for(int j=0;j<16;j++)bp[j]=rng();
            for(unsigned j=0;j<4;j++) {
                s.m_r[1+j]=H(rng());
                if(division && j>=i%5)bp[7+j]=bp[11+j];
                if(addr==d->hw.mul64 && ((i>>j)&1))bp[7+j]=0;
            }
            s.m_r[0]=0x2004;s.m_r[5]=division?0x2000:0x1e00;
            s.m_r[6]=(rng()&0xffc0)|(addr>>16);
            s.m_r[7]=H(addr);s.m_sb=rng()&15;
            // Put the return address outside the pinned fast path.
            if(!division) {bp[5]|=63;bp[6]=H(rng());}
            else if(i&2)bp[15]=0;
            auto initial=s;
            H old[16],after[16];
            memcpy(old,bp,sizeof old);
            unsigned budget=i%2?80:1+rng()%60;
            // Exercise both a return and a slice ending inside the next iteration.
            if(division && budget>63)budget=63;
            unsigned used=budget-d->local_run(budget);
            assert(used>0 && used<=budget);
            auto fast=s;
            memcpy(after,bp,sizeof after);
            s=initial;
            memcpy(bp,old,sizeof old);
            for(unsigned j=0;j<used;j++) {
                H op=d->word(d->cpu.pc());
                d->cpu.add_lpc(1);
                s.m_icount=100;
                d->cpu.execute_one(op);
            }
            assert(!memcmp(&s,&fast,sizeof s) && !memcmp(bp,after,sizeof after));
        }
    }
    d->reset();
}

static U audio[2]={};
static void native_sample(int16_t sample) {audio[0]=(audio[0]^H(sample))*16777619u;}
static void smooth_sample(int16_t sample) {audio[1]=(audio[1]^H(sample))*16777619u;}

static void video(Digivice *plain,Digivice *smooth) {
    auto buffers=new DvTween[2]{};
    unsigned f=0,index=0,moves=0;
    const char path[]="aaa....r...r..r.r..r.r...r..r.";
    unsigned us=0,fraction=0;
    for(unsigned it=0;f<501 && it<300000;it++) {
        unsigned i=f>=100?(f-100)/10:sizeof path;
        char c=i<sizeof path && f%10<2?path[i]:0;
        unsigned keys=c=='a'?DV_OK:c=='r'?DV_NEXT:0;
        int a=dv_run(plain,us,keys,4096);
        // Exercise a busy mailbox, native fallback and alternating owners.
        auto out=f%37==0?nullptr:buffers+index;
        int b=dv_run_video(smooth,us,keys,4096,out);
        assert(a==b && (a==DV_FRAME || a==DV_WAIT || a==DV_MORE));
        fraction+=us*32;
        dv_audio(plain,fraction/1000,native_sample);
        dv_audio(smooth,fraction/1000,smooth_sample);
        fraction%=1000;
        us=a==DV_WAIT?250:90;
        if(a!=DV_FRAME)continue;
        ++f;
        assert(audio[0]==audio[1] && plain->cpu.pc()==smooth->cpu.pc());
        assert(!memcmp(plain->ram,smooth->ram,RAM*sizeof(H)));
        assert(!memcmp(plain->pixels,smooth->pixels,DV_SIDE*DV_SIDE*sizeof(H)));
        if(!out || !out->count)continue;
        ++moves;
        assert(!memcmp(out->end,plain->pixels,sizeof out->end));
        assert(out->count<=DV_PARTS);
        for(unsigned j=0;j<out->count;j++) {
            auto &p=out->parts[j];
            assert(p.start+p.w*p.h<=DV_TEXELS && p.order && (p.dx || p.dy));
        }
        index^=1;
    }
    assert(f==501 && moves);
    std::printf("%s, %u native frames matched, %u with motion\n",
                dv_title(plain->model,plain->edition),f,moves);
    delete[] buffers;
}

int main(int argc,char **argv) {
    assert(argc>1);
    for(int i=1;i<argc;i++) {
        FILE *f=fopen(argv[i],"rb");
        static B header[65536];
        assert(f && fread(header,1,sizeof header,f)==sizeof header);
        fclose(f);
        U id=fnv(header,sizeof header);
        const char *why=nullptr;
        auto test=dv_open(argv[i],id,&why);
        assert(test);
        arithmetic(test);
        dv_close(test);
        auto a=dv_open(argv[i],id,&why);
        auto b=dv_open(argv[i],id,&why);
        assert(a && b);
        video(a,b);
        dv_close(a);dv_close(b);
    }
}
