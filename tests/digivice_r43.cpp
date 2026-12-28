// SPDX-License-Identifier: GPL-3.0-or-later
// g++ -std=c++20 -O2 -Wno-subobject-linkage -Imain -Icomponents/dmc -Icomponents/dmc/compat tests/digivice_r43.cpp components/dmc/isa/unsp_amalgam.cpp -o /tmp/dvr43
// /tmp/dvr43 your-unlocked-red.bin
// No cartridge data, pre-made save, writes to guest RAM or forced outcome.
#include "digivice.cpp"
#include "classic_game.h"
#include "digivice_input.h"
#include <cassert>
#include <unistd.h>
#include <initializer_list>

static DvTween motion[2];
static const char *path;
static Digivice *open_red(const char *state=nullptr) {
    const char *why=nullptr;
    auto d=dv_open(path,ARK,&why);
    assert(d && d->edition==0x25139b43);
    dv_square(d,true);
    if(state)assert(dv_load(d,state));
    for(auto &m:motion)memset(m.tiles,0,sizeof m.tiles);
    return d;
}
static bool at(unsigned frame,std::initializer_list<unsigned> times) {
    for(unsigned t:times)if(t==frame)return true;
    return false;
}
struct Driver {
    unsigned due=0;
    void step(Digivice *d,unsigned key=0,DvTween *out=nullptr) {
        for(unsigned i=0;i<500;i++) {
            if(!due)due=1000;
            unsigned dt=dv_slice_us(d,due);
            if(!dt){due+=1000;continue;}
            due-=dt;
            int status=dv_run_video(d,dt,key,4096,out);
            key=0;
            assert(status<DV_OFF);
            dv_audio(d,dt*32/1000,nullptr);
            if(status==DV_FRAME)return;
        }
        assert(false);
    }
};
static void boot(const char *home) {
    auto d=open_red();
    Driver run;
    unsigned seen=0;
    for(unsigned f=0;f<165;f++) {
        run.step(d,at(f,{100,110,120})?DV_OK:0);
        assert(!dv_battle_pad(d));
        if(f==29) {
            assert(d->boot_visible && dv_display(d)[0]==0xffff && d->pixels[0]==0);
            dv_square(d,false);
            assert(dv_display(d)==d->pixels && !d->boot_visible);
            dv_square(d,true);
            assert(d->boot_visible);
        }
        if(d->boot_visible) {
            ++seen;
            for(int y=0;y<128;y++)for(int x=0;x<128;x++) {
                int sx=19+(90*x+45)/128,sy=19+(90*y+45)/128;
                assert(dv_display(d)[y*128+x]==d->pixels[sy*128+sx]);
            }
        }
        if(f>=80)assert(!d->boot_visible);
    }
    assert(seen>=75 && dv_save(d,home));
    dv_restart(d);
    assert(!dv_battle_pad(d) && !d->boot_visible);
    run={};
    for(int f=0;f<30;f++)run.step(d);
    assert(d->boot_visible && dv_display(d)[0]==0xffff);
    printf("Boot: %u projected frames, Square / Round and restart OK\n",seen);
    dv_close(d);
}
static void walk(const char *home,const char *encounter) {
    auto d=open_red(home);
    Driver run;
    int16_t xyz[DV_FIFO][3]={};
    for(int j=0;j<DV_FIFO;j++) {
        double t=j*6.283185307179586/double(DV_FIFO);
        xyz[j][1]=int(3000*std::sin(t+1));
        xyz[j][2]=8192+int(4000*std::sin(t));
    }
    for(unsigned f=0;f<4200;f++) {
        unsigned key=at(f,{5,30,50,110,190,210,230})?DV_NEXT:
                     at(f,{75,150,290,330,365})?DV_OK:
                     at(f,{2290,3135,3750,3960})?DV_BACK:0;
        run.step(d,key);
        assert(!dv_battle_pad(d));
        if(f+1>=370 && (f+1)%10==0)dv_motion_live(d,xyz);
    }
    assert(dv_save(d,encounter));
    dv_close(d);
}
// The visible prompt is the oracle. Touch input is a fixed, independent
// script, with a deliberate wrong press in each negative control.
enum Dir { Left,Right,Up,Down };
struct Press {unsigned frame; Dir dir;};
static const Press script[]={
    {615,Up},{623,Right},{631,Down},{639,Right},
    {1128,Up},{1136,Left},{1144,Down},{1152,Right},
    {1641,Left},{1649,Up},{1657,Left},{1665,Right}
};
static bool graphic(Digivice *d,unsigned address,int y) {
    for(const auto &p:d->canvas->lists[d->active_list])
        if(p.w && p.address==address && p.y==y)return true;
    return false;
}
static void battle(const char *encounter,int z,bool smooth,int wrong=-1) {
    auto d=open_red(encounter);
    auto ref=wrong<0 && z==3?open_red(encounter):nullptr;
    if(ref){free(ref->tiles);ref->tiles=nullptr;}
    Driver run,reference;
    DvGesture g{};
    unsigned checks=0;
    const unsigned stop=wrong<0?2000:script[wrong].frame+6;
    for(unsigned f=0;f<stop;f++) {
        unsigned key=at(f,{50,130,210,290,370,450})?DV_OK:0;
        bool active=dv_battle_pad(d);
        if(f==100)assert(!active); // the banner is a demonstration
        for(int i=0;i<12;i++) {
            auto [t,dir]=script[i];
            if(f!=t && f!=t+1)continue;
            assert(active || f==t+1);
            bool down=f==t;
            if(down) {
                assert(active && graphic(d,0x6e1470+2048*dir,68));
                ++checks;
            }
            if(i==wrong)dir=dir==Left?Right:Left;
            int x=dir==Left?24:dir==Right?455:240;
            int y=dir==Up?24:dir==Down?455:240;
            if((i==3 || i==5 || i==10) && (dir==Left || dir==Right)){
                x=240+(dir==Left?-19:19)*z;y=240+36*z;
            }
            key=dv_touch_game(&g,DV_ARK,down,x,y,480,f*50000LL,active?z:0);
            if(dir==Left || dir==Right) {
                assert(key==(down?(dir==Left?DV_BACK:DV_OK):0));
            } else assert(key==(down?0:(dir==Up?DV_PREV:DV_NEXT)));
        }
        run.step(d,key,smooth?&motion[f&1]:nullptr);
        if(ref) {
            ref->repaint=true;
            reference.step(ref,key);
            assert(!memcmp(d->ram,ref->ram,RAM*sizeof(H)));
            assert(!memcmp(d->state,ref->state,sizeof(Registers)));
            assert(!memcmp(dv_display(d),dv_display(ref),128*128*2));
        }
        if(wrong<0 && at(f+1,{640,1153,1666}))assert(!dv_battle_pad(d));
        if(f+1==1999) {
            assert(graphic(d,0x2fc270,93) && graphic(d,0x2fc470,93)); // CLEAR!
            assert(fnv(dv_display(d),128*128*2)==0x542f2944);
        }
    }
    if(wrong>=0) {
        assert(dv_battle_pad(d) && graphic(d,0x6e1470+2048*script[wrong].dir,68));
        printf("Opposite touch at %u did not advance the prompt\n",script[wrong].frame);
    } else {
        auto stats=dv_stats(d);
        assert(checks==12 && !stats.stream_gap[0] && !stats.stream_gap[1]);
        printf("%s %dx: 12 inputs, 3 rounds, CLEAR! %u hits / %u misses, zero DAC gaps\n",
               smooth?"Smooth":"Native",z,stats.hits,stats.misses);
    }
    if(ref)dv_close(ref);
    dv_close(d);
}
int main(int argc,char **argv) {
    assert(argc==2);path=argv[1];
    char home[]="/tmp/dv43-home-XXXXXX",boss[]="/tmp/dv43-boss-XXXXXX";
    for(char *p:{home,boss}){int fd=mkstemp(p);assert(fd>=0);close(fd);}
    boot(home);
    walk(home,boss);
    for(int z=1;z<=4;z++)for(bool smooth:{false,true})battle(boss,z,smooth);
    battle(boss,3,false,1);
    battle(boss,3,false,5);
    unlink(home);unlink(boss);
}
