// SPDX-License-Identifier: GPL-3.0-or-later
// g++ -std=c++20 -O2 -Wno-subobject-linkage -Icomponents/dmc -Icomponents/dmc/compat tests/digivice_r36.cpp components/dmc/isa/unsp_amalgam.cpp -o /tmp/dvr36
// /tmp/dvr36 path/to/*.bin
#include "digivice.cpp"
#include <cassert>
#include <random>

static int16_t pcm[2][32];
static unsigned samples[2];
static void left(int16_t v) {assert(samples[0]<32);pcm[0][samples[0]++]=v;}
static void right(int16_t v) {assert(samples[1]<32);pcm[1][samples[1]++]=v;}

static void check_tween(const DvTween &a,const DvTween &b) {
    assert(a.count==b.count);
    if(!a.count)return;
    assert(!memcmp(a.rows,b.rows,sizeof a.rows));
    assert(!memcmp(a.base,b.base,sizeof a.base));
    assert(!memcmp(a.end,b.end,sizeof a.end));
    assert(!memcmp(a.depth,b.depth,sizeof a.depth));
    for(unsigned i=0;i<a.count;i++) {
        const DvPart &p=a.parts[i],&q=b.parts[i];
        assert(p.start==q.start && p.w==q.w && p.h==q.h && p.order==q.order);
        assert(p.x==q.x && p.y==q.y && p.dx==q.dx && p.dy==q.dy);
        assert(!memcmp(a.texels+p.start,b.texels+p.start,p.w*p.h*sizeof(H)));
        assert(!memcmp(a.spans+p.start/8,b.spans+p.start/8,p.h*sizeof a.spans[0]));
    }
}

static void compare(Digivice *d,Digivice *ref,const char *keys,bool cache) {
    if(!cache) {free(d->tiles);d->tiles=nullptr;}
    free(ref->tiles);ref->tiles=nullptr;
    dv_square(d,true);dv_square(ref,true);
    auto display=new DvTween{},control=new DvTween{};
    unsigned frames=0,lag=0,late=0;
    const unsigned end=cache?770:220;
    auto held=new DvTween{};
    std::mt19937 rng(36);
    for(U it=0;frames<end;it++) {
        assert(it<600000);
        unsigned index=(frames-100)/10;
        char key=frames>=100 && frames%10<2 && index<strlen(keys)?keys[index]:0;
        unsigned buttons=key=='a'?DV_OK:key=='r'?DV_NEXT:0;
        unsigned budget=1+rng()%7193,us=250*(1+rng()%4);
        bool smooth=(frames/65)%2==0 && !lag;
        int rc=dv_run_video(d,us,buttons,budget,smooth?display:nullptr);
        assert(rc==dv_run_video(ref,us,buttons,budget,smooth?control:nullptr) && rc<DV_OFF);
        assert(d->pc==ref->pc && !memcmp(d->cpu.m_core,ref->cpu.m_core,sizeof(*d->cpu.m_core)));
        samples[0]=samples[1]=0;
        bool playing=dv_audio(d,us*32/1000,left);
        assert(playing==dv_audio(ref,us*32/1000,right));
        assert(samples[0]==samples[1] && !memcmp(pcm[0],pcm[1],samples[0]*2));
        if(rc!=DV_FRAME)continue;
        ++frames;
        assert(!memcmp(d->ram,ref->ram,RAM*2));
        assert(!memcmp(d->state,ref->state,sizeof(Registers)));
        // The worker produces a complete picture on every frame. During a
        // slow flush the previously posted tween must stay byte-for-byte
        // intact, even though game and PCM production continue.
        assert(!memcmp(dv_display(d),dv_display(ref),32768));
        if(smooth)check_tween(*display,*control);
        if(lag) {
            ++late;
            assert(!memcmp(held,display,sizeof *display));
            --lag;
        } else if(smooth && frames%11==2 && frames+3<=end) {
            memcpy(held,display,sizeof *display);
            lag=3;
        }
    }
    assert(!lag && late);
    printf("%s, cache %d, %u frames, %u delayed\n",
           dv_title(d->model,d->edition),int(cache),frames,late);
    delete held;
    delete control;delete display;
}

// Force more unique 64x64 sprites than there are large slots. The UI
// receives the completed result even when every slot has been recycled.
static void overflow(Digivice *d,Digivice *ref) {
    for(auto x:{d,ref}) {
        x->repaint=true;
        for(int j=0;j<256;j++)x->reg(0x7300+j)=H(j*41);
        for(int j=0;j<128;j++) {
            H *s=&x->reg(0x7400+4*j);
            s[0]=H((BOOT*2)/16+128*j);
            s[1]=H((j%8)*12);
            s[2]=H(32*1024+30+(j%16)*4);
            s[3]=0xf1;
            x->reg(0x7600+j)=0;
        }
    }
    ref->render();
    d->render();
    assert(!memcmp(dv_display(d),dv_display(ref),32768));
}
int main(int argc,char **argv) {
    assert(argc>1);
    for(int i=1;i<argc;i++) {
        FILE *f=fopen(argv[i],"rb");static B header[65536];
        assert(f && fread(header,1,sizeof header,f)==sizeof header);fclose(f);
        const char *why=nullptr;
        auto open=[&](){return dv_open(argv[i],fnv(header,sizeof header),&why);};
        for(bool cache:{true,false}) {
            auto x=open(),y=open();assert(x && y);
            const char *keys=x->model==DV_ARK?"aaa....r..r.r.r.r.r.r.r.a....a....r.r.r.r.r.r.r.r.r.r.r.r.r.r.r.r.r.r.r.":
                             x->model==DV_25?"r.a.a.a.......a......r.r.r.r.a....a....r.r.r.r.r.r.r.":
                             "aaa....r..r.r.r.r.r.r.a....a....r.r.r.r.r.a";
            compare(x,y,keys,cache);
            if(cache)overflow(x,y);
            dv_close(y);dv_close(x);
        }
    }
}
