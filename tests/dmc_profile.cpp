// SPDX-License-Identifier: GPL-3.0-or-later
// Host-only. Build this translation unit instead of dmc.cpp to expose the
// instruction counter and use the same code on both sides of the comparison.
#include "dmc.cpp"
#include <cassert>
#include <string>
#include <vector>
#include <fstream>
#include "../main/dmc_damage.h"
#ifdef DMC_CANDIDATE
static uint64_t previous_ns=0;
static uint32_t last_voice=0;
static void audio_event(uint64_t ns, uint32_t voice){
    assert(ns>=previous_ns);
    assert(!voice || ((voice&65535u)>40 && (voice&65535u)<=12000));
    previous_ns=ns;
    last_voice=voice;
}
#endif
static uint32_t picture(const Dmc *d){
    uint32_t h=initial;
    for(int y=0;y<96;y++)h=hash(dmc_screen(d)+y*128,192,h);
    return h;
}
static int button(int ms,bool clock,bool saved){
    auto press=[ms](int t){return ms>=t && ms<t+115;};
    if(press(2500))return 2;
    if(press(3170))return 1;
    if(saved){
        if(press(4000)||press(5000))return 2;
        if(press(6000))return 1;
        if(press(6830))return 4;
    } else if(press(3830))return 4;
    if(press(88335))return 1;
    if(clock)return press(91665)?2:0;
    if(press(91665)||press(92500)||press(102330)||press(103000)||press(103670))return 1;
    if(press(93335)||press(94165)||press(104500)||press(105665)||press(106665))return 2;
    if(press(100000)||press(101000))return 4;
    return 0;
}
int main(int argc,char **argv){
    assert(argc==5);
    uint8_t head[65536];std::ifstream img(argv[2],std::ios::binary);
    assert(img.read(reinterpret_cast<char*>(head),sizeof head));
    const auto prefix=hash(head,sizeof head);
    Dmc *d=nullptr;
    assert(dmc_open(&d,argv[2],argv[1],prefix,std::malloc,std::free)==DMC_OK);
    const bool saved=(prefix==0xc0f1c9a2u || prefix==0xe05f1c5cu);
    const std::string mode=argv[3], state=argv[4];
    if(mode=="save" || mode=="resume"){
        if(mode=="save"){
            for(int ms=0;ms<8600;ms+=5)assert(dmc_step(d,5000,button(ms,false,saved)));
            assert(dmc_save(d,state.c_str())==DMC_OK);
        } else assert(dmc_resume(d,state.c_str())==DMC_OK);
        std::printf("%s %08x %06x ",dmc_title(prefix),picture(d),dmc_pc(d));
        for(int ms=8600;ms<18000;ms+=5)assert(dmc_step(d,5000,0));
        std::printf("%08x\n",picture(d));
    } else {
        const bool clock=(mode=="clock" || mode=="clock40");
        const bool paced=mode=="clock40" || mode=="training40";
        int next=0;
        // The Xros cue at 105.25s is a static hold. Measure its animated
        // section, and use a later moving section for Monster Hunter.
        int begin=clock?91700:prefix==0x9cdb84c2u?107500:prefix==0x7ec74954u?106500:105250;
        unsigned instructions=0,peak=0,transfers=0;
        unsigned lines=0,pixels=0;
        uint16_t shown[96][96]={};
#ifdef DMC_CANDIDATE
        uint16_t ready[96][96]={};
#endif
        std::vector<unsigned> frames;
        uint32_t previous=0;
        for(int ms=0;ms<begin+1000;ms+=5){
#ifdef DMC_CANDIDATE
            assert(dmc_step_audio(d,5000,button(ms,clock,saved),uint64_t(ms)*1000000,audio_event));
            assert(last_voice==dmc_voice(d) && previous_ns<=uint64_t(ms+5)*1000000);
#else
            assert(dmc_step(d,5000,button(ms,clock,saved)));
#endif
            auto n=d->c.take_insns();
            if(ms==9995 || ms==39995 || ms==84995 || ms==begin-5 || ms==begin+495 || ms==begin+995){
                auto checkpoint=state+"."+std::to_string(ms);
                assert(dmc_save(d,checkpoint.c_str())==DMC_OK);
            }
#ifdef DMC_CANDIDATE
            auto rows=ms>=next && dmc_screen_on(d) ? dmc_take_rows(d) : 0;
            bool present=rows!=0;
            if(present){
                auto pix=dmc_screen(d);
                for(int y=0;y<96;y++){
                    if(rows & (1u<<((y+DMC_LCD_TOP)>>4))){
                        memcpy(ready[y],pix,192);
                        if(ms>=begin)lines++;
                    }
                    assert(!memcmp(ready[y],pix,192));
                    pix+=128;
                }
            }
#else
            bool present=ms>=next && dmc_screen_on(d) && dmc_take_dirty(d);
            if(present && ms>=begin)lines+=96;
#endif
            if(present && paced)next=ms+25;
            if(present){
                DcDamage damage{};
                auto pix=dmc_screen(d);
                for(int y=0;y<96;y++,pix+=128){
                    if(!memcmp(shown[y],pix,192))continue;
                    int l=0,r=96;
                    while(shown[y][l]==pix[l])l++;
                    while(shown[y][r-1]==pix[r-1])r--;
                    dc_damage_add(&damage,y,l,r);
                }
                DcRegion windows[4];
#ifdef DMC_CANDIDATE
                auto count=dc_windows(&damage,5,windows);
#else
                unsigned count=damage.n ? 1 : 0;
                if(count)windows[0]=dc_cover(damage.row,damage.n);
#endif
                assert(count<=4);
                for(unsigned i=0;i<count;i++){
                    auto w=windows[i];
                    assert(w.l<w.r && w.t<w.b && w.r<=96 && w.b<=96 && !((w.l|w.r|w.t|w.b)&1));
                    if(i)assert(w.t>=windows[i-1].b);
                    if(ms>=begin)pixels+=dc_area(w)*25;
                    for(int y=w.t;y<w.b;y++)
                        memcpy(shown[y]+w.l,dmc_screen(d)+128*y+w.l,(w.r-w.l)*2);
                }
                for(int y=0;y<96;y++)assert(!memcmp(shown[y],dmc_screen(d)+128*y,192));
            }
            if(ms<begin)continue;
            instructions+=n;
            if(peak<n)peak=n;
            if(present){
                auto value=picture(d);
                if(previous!=value)frames.push_back(value);
                previous=value;
                transfers++;
            }
        }
        std::printf("%s %s total=%u peak=%u updates=%u lines=%u panel=%u frames=%zu",dmc_title(prefix),argv[3],
            instructions,peak,transfers,lines,pixels,frames.size());
        for(auto h:frames)std::printf(" %08x",h);
        std::puts("");
    }
    dmc_close(d);
}
