// SPDX-License-Identifier: GPL-3.0-or-later
// Host regression with local cartridges. Run from the project root.
// g++ -std=c++20 -O2 -Wno-subobject-linkage -Icomponents/dmc -Icomponents/dmc/compat tests/digivice_r31.cpp components/dmc/isa/unsp_amalgam.cpp -o /tmp/dvr31
// /tmp/dvr31 path/to/*.bin
#include "digivice.cpp"
#include <cassert>
#include <random>
#include <unistd.h>

// Compare the sprite ordering loop to the same instructions executed
// individually. Include ties in either or both halves of the sort key.
static void ordering(Digivice *d) {
    auto &s=*d->cpu.m_core;
    const U ip=d->order_loop;
    assert(ip);
    std::mt19937 rng(31);
    for(unsigned i=0;i<10000;i++) {
        for(U j=0;j<6;j++)s.m_r[j]=H(rng());
        s.m_r[5]=0x2700;s.m_r[6]=(rng()&0xffc0)|(ip>>16);
        s.m_r[7]=H(ip);s.m_sb=rng()%16;
        auto initial=s;
        H *bp=d->ram+0x2700,*mem=d->ram;
        for(int j=0;j<21;j++)bp[j]=H(rng());
        bp[1]=bp[20]=bp[18]=0;
        bp[0]=i&1?1+rng()%30:0;bp[19]=32;bp[17]=0xf00;
        H *list=mem+0xf00+bp[0]*2;
        list[0]=0xa00;list[1]=0;list[2]=0x1300;list[3]=0;
        mem[0xa00]=H(rng());mem[0x1300]=H(rng());mem[0xa01]=H(rng());
        mem[0x1301]=(i&2)?mem[0xa01]:H(rng());
        if(i&4)mem[0xa00]=mem[0x1300];
        H old[21],after[21],prev[4],next[4];
        memcpy(old,bp,sizeof old);memcpy(prev,list,sizeof prev);
        U slots=d->order_pair(s.m_r,mem,s.m_r[6],s.m_sb);
        auto fast=s;
        memcpy(after,bp,sizeof after);memcpy(next,list,sizeof next);
        s=initial;memcpy(bp,old,sizeof old);memcpy(list,prev,sizeof prev);
        U used=0;
        do {
            H op=d->word(d->cpu.pc());d->cpu.add_lpc(1);
            s.m_icount=100;d->cpu.execute_one(op);
            ++used;assert(used<200);
        } while(d->cpu.pc()!=ip);
        fast.m_icount=s.m_icount;
        assert(used==slots && !memcmp(&fast,&s,sizeof s));
        assert(!memcmp(bp,after,sizeof after) && !memcmp(list,next,sizeof next));
    }
}

static int16_t pcm[2][32];
static unsigned na,nb;
static void first(int16_t v){assert(na<32);pcm[0][na++]=v;}
static void second(int16_t v){assert(nb<32);pcm[1][nb++]=v;}

static void shape(Digivice *d,Digivice *ref) {
    const bool round=d->model==DV_25 || d->model==DV_ARK;
    assert(dv_has_mask(d)==round);
    H original[128*128];
    memcpy(original,dv_display(ref),sizeof original);
    dv_square(d,true);
    unsigned changed=0;
    for(int i=0;i<128*128;i++)if(original[i]!=dv_display(d)[i]) {
        int x=2*(i%128)-127,y=2*(i/128)-127;
        assert(x*x+y*y>=120*120);
        ++changed;
    }
    if(round)assert(changed>0 && changed<=3492);
    else assert(!changed);
    dv_square(d,false);
    assert(!memcmp(dv_display(d),original,sizeof original));
    // Load the same state under two different display preferences.
    char path[]="/tmp/dv31-XXXXXX";
    int fd=mkstemp(path);assert(fd>=0);close(fd);
    assert(dv_save(d,path));
    dv_square(d,true);
    bool ok=dv_load(d,path) && dv_load(ref,path);
    unlink(path);assert(ok);
    assert(d->square==round && !ref->square);
    assert(!memcmp(dv_display(ref),original,sizeof original));
    dv_square(ref,true);
    assert(!memcmp(dv_display(ref),dv_display(d),sizeof original));
    printf("%u exposed pixels, ",changed);
}

// Script the D-3 training screen. Check both the visible frame clock
// and two widely separated cues in the automatic part of the sequence.
// These are sample start positions in the supplied program, not wall
// clock measurements of an ESP32 or its amplifier.
static void training(Digivice *d) {
    constexpr char script[]="aaa....r..r.r.a....a..............b.a";
    unsigned frame=0,start=0,hits=0,result=0,finish=0;
    for(unsigned us=0;frame<750;us+=250) {
        assert(us<40000000);
        unsigned i=frame>=100?(frame-100)/10:unsigned(sizeof script);
        char c=(i<sizeof script && frame%10<2)?script[i]:0;
        unsigned key=c=='a'?DV_OK:c=='r'?DV_NEXT:c=='b'?DV_BACK:0;
        int r=dv_run(d,250,key,4096);
        assert(r!=DV_ERROR && r!=DV_OFF);
        for(const auto &v:d->state->voices)if(v.rate) {
            if(v.addr==0xd1990+21)++hits;
            if(v.addr==0xbd7a8+21)result=us;
            if(v.addr==0xbc972+21)finish=us;
        }
        dv_audio(d,8,nullptr);
        if(r!=DV_FRAME)continue;
        ++frame;
        if(frame==100)start=us;
        if(frame==750) {
            unsigned elapsed=us-start;
            assert(elapsed>32450000 && elapsed<32550000);
            printf("training %u us, hits %u, ending %u us, ",elapsed,hits,finish-result);
        }
    }
    assert(hits==2 && finish-result>9950000 && finish-result<10050000);
}

static void run(const char *file) {
    B input[65536];
    FILE *f=fopen(file,"rb");
    assert(f && fread(input,1,sizeof input,f)==sizeof input);
    fclose(f);
    const char *error;
    U fp=fnv(input,sizeof input);
    auto d=dv_open(file,fp,&error);
    if(d && d->model==DV_D3) {
        training(d);
        dv_close(d);
        d=dv_open(file,fp,&error);
    }
    auto ref=dv_open(file,fp,&error);
    assert(d && ref && d->memo && d->tiles);
    free(ref->memo);ref->memo=nullptr;
    free(ref->tiles);ref->tiles=nullptr;
    ref->order_loop=0;
    std::mt19937 rng(31);
    const char *keys="aaa.............a.rrrarr";
    H previous[128*128]={};
    unsigned frame=0;
    for(unsigned call=0;frame<420;call++) {
        assert(call<200000);
        unsigned j=frame>=100?(frame-100)/10:100;
        char key=(j<strlen(keys) && frame%10<2)?keys[j]:0;
        unsigned k=key=='a'?DV_OK:key=='r'?DV_NEXT:0;
        unsigned budget=1024+rng()%6144;
        int result=dv_run(d,1000,k,budget);
        assert(result==dv_run(ref,1000,k,budget) && result!=DV_ERROR && result!=DV_OFF);
        assert(d->pc==ref->pc && !memcmp(d->cpu.m_core,ref->cpu.m_core,sizeof(*d->cpu.m_core)));
        na=nb=0;
        bool playing=dv_audio(d,32,first);
        assert(playing==dv_audio(ref,32,second));
        assert(na==nb && !memcmp(pcm[0],pcm[1],na*sizeof(int16_t)));
        if(result!=DV_FRAME)continue;
        ++frame;
        assert(!memcmp(d->ram,ref->ram,RAM*sizeof(H)));
        assert(!memcmp(dv_display(d),dv_display(ref),128*128*sizeof(H)));
        // A partial update from the previous frame must be complete.
        const DvBounds *bounds=dv_bounds(d);
        for(int y=0;y<DV_SIDE;y++) {
            int l=bounds->left[y],r=bounds->right[y];
            if(l>=r)continue;
            assert(r<=DV_SIDE);
            int a=y*DV_SIDE+l;
            memcpy(previous+a,dv_display(d)+a,(r-l)*sizeof(H));
        }
        assert(!memcmp(previous,dv_display(d),sizeof previous));
        if(frame==200) {
            shape(d,ref);
            memcpy(previous,dv_display(d),sizeof previous);
        }
    }
    ordering(d);
    printf("%s OK\n",dv_title(d->model,d->edition));
    dv_close(ref);dv_close(d);
}
int main(int argc,char **argv) {
    assert(argc>=2);
    for(int i=1;i<argc;i++)run(argv[i]);
}
