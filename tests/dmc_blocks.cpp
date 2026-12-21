// SPDX-License-Identifier: GPL-3.0-or-later
// Host only. Compare each accelerated partial block with the interpreter
// using the user's verified code and mask ROM. No game data is distributed.
#include "dmc.cpp"
#include <cassert>
#include <fstream>
#include <random>
#include <vector>

static void compare_blocks(Dmc *d){
    auto &c=d->c;
    auto &s=*c.m_core;
    auto &g=d->g;
    const auto original=s;
    static uint16_t original_ram[4096],init[4096],expected[4096];
    memcpy(original_ram,g.ram,sizeof original_ram);
    std::mt19937 prng(19);
    auto next=[&](){return uint16_t(prng());};
    int cases=0;
    for(auto [off,len]: {std::pair{4,54},{19,36},{29,36},{39,36},{49,113},{-1,33}}){
        for(int k=0;k<2048;k++){
            uint32_t pc=off<0?(c.pendulum?0x54fc:0x53db):c.random_pc+off;
            for(int i=0;i<8;i++)s.m_r[i]=next();
            s.m_r[0]=0xfdc;s.m_r[5]=0xfdd;s.m_r[7]=pc&65535;
            s.m_r[6]=(next()&0xffc0)|(pc>>16);
            s.m_sb=next()&15;
            // Cover whole blocks as well as a budget exhausted inside one.
            s.m_icount=len-1-(k%4==0 ? int(prng()%unsigned(len)) : 0);
            for(int j=0;j<8;j++)g.ram[0x600+j]=k==1?0:next();
            for(int j=0;j<12;j++)g.ram[0xfd8+j]=next();
            memcpy(init,g.ram,sizeof init);
            const auto start=s;
            c.accelerate=false;c.execute_run();
            const auto goal=s;
            memcpy(expected,g.ram,sizeof expected);
            s=start;
            memcpy(g.ram,init,sizeof init);
            c.accelerate=true;c.execute_run();
            assert(!c.fault && !memcmp(&goal,&s,sizeof s));
            assert(!memcmp(expected,g.ram,sizeof expected));
            cases++;
        }
    }
    s=original;
    memcpy(g.ram,original_ram,sizeof original_ram);
    std::printf("PASS %s: %d interpreter comparisons\n",d->ed->title,cases);
}

struct Sound {uint64_t ns;uint32_t voice;};
static std::vector<Sound> notes;
static void change(uint64_t ns,uint32_t voice){
    if(notes.empty() ? voice!=0 : voice!=notes.back().voice)notes.push_back({ns,voice});
}
static void xros_player(Dmc *d) {
    assert(d->ed->calls==3);
    for(int ms=0;ms<2000;ms+=5)assert(dmc_step(d,5000,0));
    d->capture(*d->save);
    unsigned total=0;
    for(unsigned id=0;id<28;id++){
        assert(d->restore(*d->save));
        // In this temporary test machine only, queue a soundtrack entry
        // in the native sequencer. Leave the PWM and note data to the ROM.
        auto &g=d->g;
        g.ram[0xd0d]=g.ram[0xd11]=g.ram[0xd12]=1;
        const unsigned score=2*d->rom.read16(0x40000+4*id);
        g.ram[0xd15]=uint16_t(score+2);
        notes.clear();
        for(int ms=0;ms<20000 && g.ram[0xd0d];ms+=5)
            assert(dmc_step_audio(d,5000,0,uint64_t(ms)*1000000,change));
        assert(!notes.empty() && !g.ram[0xd0d] && notes.back().voice==0);
        const bool penc=!(id>=2 && id<=8) && id!=10 && id!=24 && id!=25;
        int starts=0;
        for(unsigned i=0;i+1<notes.size();i++){
            auto v=notes[i].voice;
            assert(notes[i].ns<=notes[i+1].ns);
            if(!v)continue;
            assert(bool(v & DMC_TONE_PENC)==penc);
            starts++;
            if(id==23 || id==26){
                uint64_t duration=notes[i+1].ns-notes[i].ns;
                // Both effects alternate notes and rests. Read each
                // length from the score, including its 8 short attacks.
                unsigned ticks=d->rom.read16(score+4+8*(starts-1));
                uint64_t expected=uint64_t(ticks+1)*500000;
                assert(duration+510000>=expected && duration<=expected+510000);
                if(starts<=8)assert(ticks==8 && duration<5100000);
            }
        }
        total+=starts;
        assert(starts>0);
        if(id==23 || id==26)assert(starts==32);
        if(id==0){
            assert((notes[0].voice&65535)==3948);
            const auto ns=notes[1].ns-notes[0].ns;
            assert(ns>54000000 && ns<57000000);
        }
        if(id==15){
            // Two matching passages in the PenC reference have a gap
            // after each of these two 4183 Hz notes.
            assert(notes.size()==15 && starts==12);
            for(unsigned i:{0u,11u}){
                assert((notes[i].voice&65535)==4183 && !notes[i+1].voice);
                const auto gap=notes[i+2].ns-notes[i+1].ns;
                assert(gap>63000000 && gap<66000000);
            }
        }
    }
    std::printf("PASS Xros: 28 sequences, %u sounding events, DMC/PenC, short tones and rests\n",total);
}
int main(int argc,char **argv){
    assert(argc==3);
    uint8_t h[65536];
    std::ifstream f(argv[2],std::ios::binary);
    assert(f.read(reinterpret_cast<char*>(h),sizeof h));
    Dmc *d=nullptr;
    assert(dmc_open(&d,argv[2],argv[1],hash(h,sizeof h),std::malloc,std::free)==DMC_OK);
    compare_blocks(d);
    if(d->ed->calls==3)xros_player(d);
    dmc_close(d);
}
