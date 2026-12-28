// SPDX-License-Identifier: GPL-3.0-or-later
// g++ -std=c++20 -O2 -Wno-subobject-linkage -Icomponents/dmc -Icomponents/dmc/compat tests/digivice_r44.cpp components/dmc/isa/unsp_amalgam.cpp -o /tmp/dvr44
// /tmp/dvr44 your-unlocked-red.bin
#include "digivice.cpp"
#include <cassert>
#include <random>
#include <map>
#include <unistd.h>

static const char *rom;
static char file[]="/tmp/ark44-XXXXXX";
static Digivice *open_red(const char *save=nullptr,bool reference=false) {
    const char *why;
    Digivice *d=dv_open(rom,ARK,&why);
    assert(d && d->edition==0x25139b43);
    if(reference) {
        free(d->tiles);d->tiles=nullptr;
        free(d->memo);d->memo=nullptr;
        d->draw.ratio=0;
    }
    dv_square(d,true);
    if(save)assert(dv_load(d,save));
    return d;
}
static void arithmetic() {
    auto d=open_red();
    assert(d->draw.ratio);
    auto &s=*d->cpu.m_core;
    std::mt19937 rng(249);
    unsigned count=0;
    // End both inside and exactly after a helper. Check the guest scratch
    // stack and shift register as well as the division result.
    for(unsigned k=0;k<75000;k++) {
        U sp=17+rng()%(RAM-23);H *p=d->ram+sp;
        for(int i=-17;i<=6;i++)p[i]=rng();
        U a=rng()>>(rng()%26),b=rng()>>(rng()%32);
        if(k%8==0)a=H(rng());
        if(k%8==1)b=rng()%8192;
        if(k%8==2)b=1;
        Digivice::put_pair(p+3,(k&8)?0-a:a);
        Digivice::put_pair(p+5,(k&16)?0-b:b);
        for(int i=0;i<8;i++)s.m_r[i]=H(rng());
        s.m_r[0]=sp;s.m_r[6]=(s.m_r[6]&0xffc0)|6;s.m_r[7]=0x140;s.m_sb=rng()&15;
        H old[24],fast[24];
        memcpy(old,p-17,sizeof old);
        auto original=s;
        U n=Digivice::ark_ratio(s.m_r,d->ram,s.m_r[6],s.m_sb,1400);
        if(!n) {
            assert(!memcmp(&s,&original,sizeof s) && !memcmp(old,p-17,sizeof old));
            continue;
        }
        s=original;memcpy(p-17,old,sizeof old);
        assert(!Digivice::ark_ratio(s.m_r,d->ram,s.m_r[6],s.m_sb,n-1));
        assert(!memcmp(&s,&original,sizeof s) && !memcmp(old,p-17,sizeof old));
        assert(!d->local_run(n));
        auto result=s;
        memcpy(fast,p-17,sizeof fast);
        s=original;memcpy(p-17,old,sizeof old);
        for(U i=0;i<n;i++) {
            auto op=d->word(d->cpu.pc());
            d->cpu.add_lpc(1);s.m_icount=100;d->cpu.execute_one(op);
        }
        assert(!memcmp(&s,&result,sizeof s) && !memcmp(p-17,fast,sizeof fast));
        ++count;
    }
    printf("Division matched single stepping in %u spans, %u fallbacks\n",count,75000-count);
    dv_close(d);
    for(U i=0;i<32768;i++) {
        U a=(i&31)|((i&0x7fe0)<<1)|((i>>4)&32);
        U b=((32767-i)&31)|(((32767-i)&0x7fe0)<<1)|(((32767-i)>>4)&32);
        U c=Digivice::half_pair(a|(b<<16),b|(a<<16));
        assert(c==0x10001u*Digivice::blend_pixel(a,b,32));
    }
}
static U pcm[2];
static void sound0(int16_t x){pcm[0]=(pcm[0]^H(x))*16777619u;}
static void sound1(int16_t x){pcm[1]=(pcm[1]^H(x))*16777619u;}
static unsigned interruptions;
static void scene(const char *name,bool start,unsigned end,std::map<unsigned,unsigned> keys,
                  unsigned walk=0,bool group=false) {
    auto d=open_red(start?nullptr:file),ref=open_red(start?nullptr:file,true);
    Digivice *restore=nullptr;
    unsigned due=0,frame=0,three=0,steps=0;
    int16_t xyz[DV_FIFO][3]={};
    for(int j=0;j<DV_FIFO;j++) {
        double t=j*6.283185307179586/double(DV_FIFO);
        xyz[j][1]=int(3000*std::sin(t+1));xyz[j][2]=8192+int(4000*std::sin(t));
    }
    for(unsigned n=0;frame<end;n++) {
        assert(n<end*500);
        if(!due)due=1000;
        unsigned dt=dv_slice_us(d,due);
        assert(dt==dv_slice_us(ref,due));
        if(!dt){due+=1000;continue;}
        due-=dt;
        unsigned key=keys[frame];keys[frame]=0;
        ref->repaint=true;
        int r=dv_run(d,dt,key,4096);
        assert(r<DV_OFF && r==dv_run(ref,dt,key,4096));
        if(restore) {
            assert(r==dv_run(restore,dt,key,4096));
            dv_audio(restore,dt*32/1000,nullptr);
        }
        assert(!memcmp(d->cpu.m_core,ref->cpu.m_core,sizeof *d->cpu.m_core));
        assert(dv_audio(d,dt*32/1000,sound0)==dv_audio(ref,dt*32/1000,sound1));
        assert(pcm[0]==pcm[1]);
        if(r!=DV_FRAME) {
            if(!restore && dv_video_pending(d) && !d->motion && !key) {
                assert(dv_save(d,file) && dv_save(ref,file));
                restore=open_red(file);
                assert(dv_video_pending(restore) && !restore->has_picture);
                for(int i=0;i<DV_SIDE*DV_SIDE;i++)assert(!dv_display(restore)[i]);
                ++interruptions;
            }
            continue;
        }
        assert(!memcmp(d->ram,ref->ram,RAM*2));
        assert(!memcmp(d->state,ref->state,sizeof(Registers)));
        assert(!memcmp(dv_display(d),dv_display(ref),DV_SIDE*DV_SIDE*2));
        if(restore) {
            assert(restore->has_picture && !dv_video_pending(restore));
            assert(!memcmp(dv_display(d),dv_display(restore),DV_SIDE*DV_SIDE*2));
            dv_close(restore);restore=nullptr;
        }
        ++frame;
        if(walk && frame>=walk && frame%10==0) {
            bool accepted=dv_motion_live(d,xyz);
            assert(accepted==dv_motion_live(ref,xyz));steps+=accepted;
        }
        if(group) {
            bool trainer=false,partner=false,player=false;
            for(const auto &p:d->canvas->lists[d->active_list]) {
                trainer|=p.address==0xed5070;partner|=p.address==0x9ff870;
                player|=p.address==0x9a2870;
            }
            three+=trainer && partner && player;
        }
    }
    printf("%s %u frames, %u motion IRQs, %u matched trio frames, %u partial resumes so far\n",
           name,end,steps,three,interruptions);
    assert(!group || three);
    assert(!walk || steps);
    assert(!d->stream_gap[0] && !d->stream_gap[1]);
    assert(dv_save(d,file));
    dv_close(d);dv_close(ref);
}
int main(int argc,char **argv) {
    assert(argc==2);rom=argv[1];
    int fd=mkstemp(file);assert(fd>=0);close(fd);
    arithmetic();
    scene("boot",true,165,{{100,DV_OK},{110,DV_OK},{120,DV_OK}});
    scene("map menu",false,105,{{5,DV_NEXT},{30,DV_NEXT},{50,DV_NEXT},{75,DV_OK}});
    scene("area 2-2",false,1340,{{5,DV_NEXT},{32,DV_NEXT},{60,DV_OK},{93,DV_NEXT},
        {125,DV_OK},{155,DV_OK},{185,DV_OK},{245,DV_BACK},{1100,DV_BACK},
        {1150,DV_BACK},{1220,DV_BACK}},310);
    scene("Ruki, Renamon and Guilmon",false,900,{{110,DV_OK},{360,DV_OK},
        {510,DV_OK},{760,DV_OK}},10,true);
    assert(interruptions);
    assert(!unlink(file));
}
