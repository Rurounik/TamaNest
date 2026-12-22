// SPDX-License-Identifier: GPL-3.0-or-later
// Compile with tests/dmc_test.py. Only temporary files are written.
#include "dmc.h"
#include <array>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

extern "C" unsigned dmc_test_xros_frame(const Dmc *);
extern "C" unsigned dmc_test_clock(const Dmc *);
static int remaining,live;
static void *limited(size_t n) {
    if(!remaining) return nullptr;
    --remaining;
    auto p=std::malloc(n);
    if(p) ++live;
    return p;
}
static void unmap(void *p) {if(p)--live;std::free(p);}
static std::vector<char> readfile(const char *path){
    std::ifstream f(path,std::ios::binary);
    return std::vector<char>(std::istreambuf_iterator<char>(f),{});
}
static uint32_t fnv(const void *data,size_t n,uint32_t h=2166136261u) {
    auto p=static_cast<const unsigned char*>(data);
    while(n--)h=(h^*p++)*16777619u;
    return h;
}
static uint32_t screen(Dmc *d,const char *label=nullptr) {
    auto pix=dmc_screen(d);
    uint32_t h=2166136261u;
    FILE *f=nullptr;
    if(label && std::getenv("DMC_CAPTURES")){
        std::string path=std::string(std::getenv("DMC_CAPTURES"))+"/"+label+".ppm";
        f=std::fopen(path.c_str(),"wb");assert(f);std::fprintf(f,"P6\n96 96\n255\n");
    }
    for(int y=0;y<DMC_HEIGHT;y++){
        h=fnv(pix,192,h);
        if(f) for(int i=0;i<DMC_WIDTH;i++){
            auto c=pix[i];std::fputc((c>>11)*255/31,f);std::fputc((c>>5&63)*255/63,f);std::fputc((c&31)*255/31,f);
        }
        pix+=DMC_PITCH;
    }
    if(f)std::fclose(f);
    return h;
}
static void check(Dmc *d,int ms,int b=0){
    for(int t=0;t<ms;t+=5)assert(dmc_step(d,5000,b));
}
int main(int argc,char **argv) {
    assert(argc==3);
    const char *bios=argv[1], *image=argv[2];
    uint8_t header[65536]; std::ifstream f(image,std::ios::binary);
    assert(f.read(reinterpret_cast<char*>(header),sizeof header));
    uint32_t fp=fnv(header,sizeof header),first;std::memcpy(&first,header,4);
    assert(dmc_header(first,8388608) && !dmc_header(first,4194304));
    const char *name=dmc_title(fp);
    assert(name);
    const bool has_save=fp==0xc0f1c9a2u || fp==0xe05f1c5cu;
    Dmc *d=nullptr;
    for(int i=0;i<4;i++){
        remaining=i;
        assert(dmc_open(&d,image,bios,fp,limited,unmap)==DMC_NOMEM);
        assert(!d && !live);
    }
    remaining=200;
    assert(dmc_open(&d,image,image,fp,limited,unmap)==DMC_BIOS && !live);
    remaining=200;
    assert(dmc_open(&d,image,bios,fp,limited,unmap)==DMC_OK);
    assert(dmc_resume(d,"missing.sav")==DMC_OK);
    std::remove("guest.tmp");std::remove("guest");
    uint32_t logo=0,egg=0,awake=0,status=0;int notes=0,frames=0;
    unsigned xros=0;
    bool slept=false; unsigned clock=0;
    unsigned predictions=0;
    int64_t deadline=0;
    for(int ms=0;ms<100000;ms+=5){
        auto key=[ms](int start){return start<=ms && ms<start+115;};
        int b=0;
        if(key(2500))b=2;
        if(has_save){
            if(key(3170)||key(6000))b=1;
            if(key(4000)||key(5000))b=2;
            if(key(6830))b=4;
        } else {
            if(key(3170))b=1;
            if(key(3830))b=4;
        }
        if(key(88335)||key(91665))b=1;
        if(key(93335))b=2;
        if(key(95835))b=4;
        assert(dmc_step(d,5000,b));
        if(ms>=40000 && ms<88000 && !dmc_screen_on(d)){
            const uint32_t left=dmc_next_minute_us(d);
            if(left){
                unsigned seconds=60-dmc_test_clock(d)%60;
                assert(left<=(seconds*1000000u) && left>(seconds-1)*1000000u);
                int64_t target=ms*1000LL+left;
                if(predictions)assert(target==deadline || target==deadline+60000000);
                deadline=target;
                ++predictions;
            }
        }
        if(dmc_note(d))notes++;
        if(dmc_take_dirty(d)){
            frames++;
            if(fp==0x9cdb84c2u && ms>=3900 && ms<18000){
                const auto id=dmc_test_xros_frame(d);
                if(id>=0x105 && id<=0x107){
                    unsigned flag=1u<<(id-0x105);
                    if(!(xros&flag))screen(d,id==0x105?"egg1":id==0x106?"egg2":"egg3");
                    xros|=flag;
                } else if(id>=0x1fa && id<=0x1fd && !(xros&8)){
                    screen(d,"newborn");
                    xros|=8;
                }
            }
        }
        if(ms==1700){assert(dmc_screen_on(d));logo=screen(d,"logo");}
        if(ms==9850){assert(dmc_screen_on(d));egg=screen(d,"egg");}
        if(ms>=40000 && ms<88000 && !dmc_screen_on(d))slept=true;
        if(ms==40000)clock=dmc_test_clock(d);
        if(ms==80000){
            assert(dmc_test_clock(d)-clock==40);
            assert(dmc_save(d,"sleep")==DMC_OK);
            auto pc=dmc_pc(d);
            dmc_restart(d);
            assert(dmc_resume(d,"sleep")==DMC_OK && dmc_pc(d)==pc);
        }
        if(ms==89995){assert(dmc_screen_on(d));awake=screen(d,"awake");}
        if(ms==94995){assert(dmc_screen_on(d));status=screen(d,"status");}
        if(ms==95500)assert(dmc_save(d,"guest")==DMC_OK);
    }
    assert(predictions>500);
    if(fp==0x9cdb84c2u){
        std::printf("Xros frames=%x egg=%08x\n",xros,egg);
        assert(xros==15 && egg==0x18fcd953u);
    }
    assert(notes>0 && slept && frames>6 && logo!=egg && status!=awake && awake!=logo);
    uint32_t final=screen(d),pc=dmc_pc(d),pages=dmc_pages(d);
    assert(dmc_save(d,"expected")==DMC_OK);
    // Replay an independent route from the sleeping checkpoint. MH starts
    // as a hatchable egg for longer, so let its own timers run first.
    assert(dmc_resume(d,"sleep")==DMC_OK);
    if(fp==0x7ec74954u) {
        for(int j=0;j<18000;++j)assert(dmc_step(d,100000,0));
    }
    uint32_t food=0, training=0;
    for(int ms=80005;ms<115000;ms+=5){
        auto key=[ms](int start){return start<=ms && ms<start+115;};
        int b=0;
        if(key(88335)||key(91665)||key(92500)||key(102330)||key(103000)||key(103670))b=1;
        if(key(93335)||key(94165)||key(104500)||key(105665)||key(106665)||
           key(107500)||key(108335)||key(109165))b=2;
        if(key(100000)||key(101000))b=4;
        check(d,5,b);
        if(ms==89495)screen(d,"home");
        if(ms==93745)screen(d,"meal");
        if(ms==95245)food=screen(d,"food");
        if(ms==105495)training=screen(d,"training");
        if(ms==108495)screen(d,"action");
    }
    assert(dmc_screen_on(d) && food!=training && training!=logo);
    dmc_close(d);assert(live==0);
    // Same image, a 12-page budget. Force the SD cache and resume a
    // snapshot in a new instance, including interrupted FAT replacement.
    remaining=16;
    assert(dmc_open(&d,image,bios,fp,limited,unmap)==DMC_OK && dmc_pages(d)==12);
    assert(std::rename("guest","guest.tmp")==0);
    assert(dmc_resume(d,"guest")==DMC_OK);
    for(int ms=95505;ms<100000;ms+=5) check(d,5,(ms>=95835 && ms<95950)?4:0);
    assert(dmc_pc(d)==pc && screen(d)==final);
    assert(dmc_save(d,"resumed")==DMC_OK);
    auto a=readfile("expected"),b=readfile("resumed");
    assert(a.size()==b.size() && a.size()>57000);
    assert(a==b);
    a[a.size()/2]^=0x40;
    {std::ofstream out("bad",std::ios::binary);out.write(a.data(),a.size());}
    assert(dmc_resume(d,"bad")==DMC_BAD_SAVE && screen(d)==final);
    {std::ofstream out("short",std::ios::binary);out.write(a.data(),20);}
    assert(dmc_resume(d,"short")==DMC_BAD_SAVE);
    if(std::ifstream("other").good())assert(dmc_resume(d,"other")==DMC_BAD_SAVE);
    std::remove("other");assert(std::rename("guest","other")==0);
    dmc_restart(d);check(d,1705);assert(screen(d)==logo);
    dmc_close(d);assert(!live);
    std::printf("%-15s %08x %08x %08x %08x  pages=%u  frames=%d  sound_ms=%d  save=%zu  PASS\n",
                name,logo,egg,awake,status,pages,frames,notes*5,b.size());
}
