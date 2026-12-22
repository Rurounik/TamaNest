// SPDX-License-Identifier: GPL-3.0-or-later
// Optional host replay. Run tests/dmc_test.py with --day HOUR.
// The cartridges, BIOS and all generated states remain on the test host.
#include "dmc.cpp"
#include "../main/nest_minute.h"
#include <cassert>
#include <cstdlib>
#include <fstream>
#include <vector>

namespace {
constexpr int64_t step=5000, second=1000000, day=86400*second;
struct Change {
    uint64_t ns;
    uint32_t value;
    bool operator==(const Change &) const = default;
};
struct Trace {
    std::vector<Change> tones,screen,pet;
    std::vector<Saved> states;
    unsigned wakes=0,naps=0;
};
Trace *output;
uint32_t previous;
int64_t pending;
void sound(uint64_t ns,uint32_t voice){
    if(voice==previous)return;
    assert(!pending);
    output->tones.push_back({ns,voice});
    previous=voice;
}

// Select a new egg through the cartridge's own menus and start in the dark.
void start(Dmc *d,unsigned hour){
    bool direct=d->ed->prefix!=0xc0f1c9a2u && d->ed->prefix!=0xe05f1c5cu;
    const auto m=layout(*d->ed);
    const auto *ram=d->g.ram;
    bool sync=false,home=false;
    int off=0;
    for(int ms=0;ms<230000;ms+=5){
        if(ms==3000 && d->ed->pendulum)
            direct=d->ed->calls!=4 && ram[0xc9c]==2;
        auto key=[ms](int at){return ms>=at && ms<at+115;};
        unsigned keys=0;
        if(key(2500) || (!direct && (key(4000)||key(5000))))keys=2;
        if(key(3170) || (!direct && key(6000)))keys=1;
        if(key(direct?3830:6830))keys=4;
        assert(dmc_step(d,step,keys));
        if(ms<9500)continue;
        if(!sync)sync=dmc_sync_clock(d,hour*3600);
        if(ram[m.home]==4 && ram[m.pet]==0x9876 && !ram[m.pet+m.flag])home=true;
        if(home && !dmc_screen_on(d) && !dmc_pins(d).service && !dmc_motion_listening(d))++off;
        else off=0;
        if(off==50){assert(sync);return;}
    }
    assert(false && "Failed to start in idle state");
}

Trace replay(const char *bios,const char *cart,uint32_t fp,unsigned hour,bool sleep){
    Dmc *d=nullptr;
    assert(dmc_open(&d,cart,bios,fp,std::malloc,std::free)==DMC_OK);
    start(d,hour);
    int64_t local;
    assert(dmc_clock_sample(d,&local) && local/second==dmc_test_clock(d));
    assert(std::abs(60*second-local%(60*second)-dmc_next_minute_us(d))<=1);
    Trace out;
    output=&out;
    previous=0;
    out.states.reserve(13);
    d->capture(out.states.emplace_back());
    const auto *species=&d->g.ram[layout(*d->ed).pet+4];
    auto id=*species;
    NestMinute credit={};
    bool lit=false;
    int64_t wall=0,retry=0,quiet=0,woke=0,target=0,slept=0;
    unsigned cost=NEST_START_COST,quiet_steps=0;
    for(int64_t t=0;t<day;t+=step){
        const bool silent=!lit && !dmc_motion_listening(d) && !dmc_pins(d).service && !dmc_voice(d);
        quiet=silent && !credit.left?quiet+step:0;
        if(sleep && quiet>=350000 && wall>=retry){
            uint32_t left=dmc_next_minute_us(d);
            auto plan=nest_plan(wall,left?wall+left:0,cost);
            retry=wall+2000000;
            if(plan.wake_us && plan.target_us<=day){
                target=plan.target_us;
                slept=(plan.wake_us-wall)/step*step;
                wall+=slept;
                woke=wall;
                quiet_steps=0;
                retry=target+350000;
                nest_minute_begin(&credit,slept,wall,1);
                ++out.naps;
            }
        }
        // Charge a wall-time step per 100 silent steps. Visible steps
        // always cost their full duration. Never jump the guest clock.
        bool real=!credit.left || !silent || ++quiet_steps%100==0;
        const auto borrowed=nest_minute_take(&credit,silent,real?0:step);
        wall+=step-borrowed;
        pending=wall-t-step;
        assert(pending==credit.left);
        if(!pending && woke){
            assert(wall<=target);
            cost=nest_cost(cost,slept/1000,(wall-woke)/1000);
            woke=0;
        }
        assert(dmc_step_audio(d,step,0,t*1000,sound));
        if(lit!=dmc_screen_on(d)){
            assert(!pending);
            lit=!lit;
            if(lit){assert(dmc_test_clock(d)%60==0);++out.wakes;}
            out.screen.push_back({uint64_t(wall)*1000,lit});
        }
        if(id!=*species){
            assert(!pending);
            id=*species;
            out.pet.push_back({uint64_t(wall)*1000,id});
        }
        if((t+step)%(7200*second)==0)d->capture(out.states.emplace_back());
    }
    assert(wall==day && !credit.left && (!sleep || out.naps));
    dmc_close(d);
    output=nullptr;
    return out;
}
}
#ifdef DMC_CLOCK_TEST
// Independent measurement from the native half-second and its deadline.
// This also works during screens where production sync intentionally defers.
extern "C" int64_t test_phase(Dmc *d){
    return int64_t(dmc_test_clock(d))*second+500000*(1+native_clock(d)[4])
        -int64_t(d->g.m_timers[2].next-d->deadline)/96;
}
extern "C" void clock_run(Dmc *,unsigned,const char *);
#endif
int main(int argc,char **argv){
    assert(argc==4 || argc==6);
    unsigned hour=std::strtoul(argv[3],nullptr,10);
    assert(hour<24);
    uint8_t header[65536];
    std::ifstream f(argv[2],std::ios::binary);
    assert(f.read(reinterpret_cast<char*>(header),sizeof header));
    const auto fp=hash(header,sizeof header);
#ifdef DMC_CLOCK_TEST
    if(argc==6){
        Dmc *d=nullptr;
        assert(dmc_open(&d,argv[2],argv[1],fp,std::malloc,std::free)==DMC_OK);
        start(d,hour);
        auto t=native_clock(d);
        const uint16_t flag=d->ed->pendulum?0xd21:0xd03;
        auto &fast=d->g.ram[d->ed->calls?d->c.relocate_ram(flag):flag];
        assert(!fast && t[3]==1);
        const auto before=test_phase(d);
        fast=1;
        assert(!dmc_next_minute_us(d) && !dmc_sync_clock(d,12345));
        fast=0;
        t[3]=0;
        assert(!dmc_sync_clock(d,12345));
        t[3]=1;
        assert(!dmc_sync_clock(d,86400) && before==test_phase(d));
        clock_run(d,std::strtoul(argv[4],nullptr,10),argv[5]);
        dmc_close(d);
        return 0;
    }
#endif
    const auto a=replay(argv[1],argv[2],fp,hour,false);
    const auto b=replay(argv[1],argv[2],fp,hour,true);
    assert(a.screen==b.screen && a.tones==b.tones && a.pet==b.pet);
    assert(a.states.size()==13 && b.states.size()==13);
    for(size_t i=0;i<13;i++)assert(!std::memcmp(&a.states[i],&b.states[i],sizeof(Saved)));
    std::printf("PASS %s 24h from %02u:00, %u wakes, %u naps, %zu tone changes, 13 matching states\n",
                dmc_title(fp),hour,b.wakes,b.naps,b.tones.size());
}
