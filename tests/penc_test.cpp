// SPDX-License-Identifier: GPL-3.0-or-later
// Linux replay of personal PenC images on the production 231024A core.
// The dump is opened read-only. Checkpoints live in the runner's temp dir.
#include "dmc.cpp"
#include "../main/penc_feedback.h"
#include "../main/penc_motion.h"
#include <cassert>
#include <cstdlib>
#include <fstream>
#include <string>

static uint32_t screen(Dmc *d,const char *label=nullptr) {
    auto pix=dmc_screen(d);
    uint32_t h=2166136261u;
    FILE *f=nullptr;
    if(label && std::getenv("DMC_CAPTURES")){
        std::string path=std::string(std::getenv("DMC_CAPTURES"))+"/"+label+".ppm";
        f=std::fopen(path.c_str(),"wb");assert(f);std::fprintf(f,"P6\n96 96\n255\n");
    }
    for(int y=0;y<DMC_HEIGHT;y++){
        h=hash(pix,192,h);
        if(f) for(int i=0;i<DMC_WIDTH;i++){
            auto c=pix[i];std::fputc((c>>11)*255/31,f);std::fputc((c>>5&63)*255/63,f);std::fputc((c&31)*255/31,f);
        }
        pix+=DMC_PITCH;
    }
    if(f)std::fclose(f);
    return h;
}
static unsigned notes,previous,first;
static uint64_t timestamp;
static void event(uint64_t ns,uint32_t voice){
    assert(ns>=timestamp); timestamp=ns;
    if(voice){
        assert((voice&DMC_TONE_PENC) && (voice&65535u)>40 && (voice&65535u)<=12000);
        if(!first)first=voice&65535u;
        if(voice!=previous)notes++;
    }
    previous=voice;
}

// Exercise the native note start and end on temporary copies at all
// three volume levels. Leave the guest used in the replay unchanged.
static void volume_test(Dmc *d,bool godzilla){
    d->capture(*d->save);
    for(unsigned level=0;level<3;level++){
        assert(d->restore(*d->save));
        d->g.ram[godzilla?0xd14:0xcac]=level;
        for(int i=0;i<80;i++)assert(dmc_step(d,1000,2));
        const unsigned tone=dmc_voice(d);
        assert(bool(tone)==bool(level));
        if(level){
            assert(tone&DMC_TONE_PENC);
            assert(bool(tone&DMC_TONE_SOFT)==(level==1));
        }
    }
    assert(d->restore(*d->save));
}
// Replay a changing cadence on a snapshot. A return impulse and an extra
// electrical contact inside the ROM debounce must not generate a second sound.
static void motion_test(Dmc *d,unsigned count,bool godzilla,bool egg){
    assert(dmc_motion_listening(d));
    Saved start{};
    d->capture(start);
    const unsigned base=d->g.ram[count];
    for(unsigned level=0;level<=2;++level){
        assert(d->restore(start));
        d->g.ram[godzilla?0xd14:0xcac]=level;
        assert(dmc_pendulum_state(d).volume==level);
        PencFeedback fx{};
        PencMotion motion{};
        int until=0;
        unsigned hits=0,requests=0,played=0;
        for(int t=0;t<1200;++t){
            if(!(t%8)){
                int16_t a[3]={0,0,8192};
                for(int start_ms:{160,432,624,776}){
                    int x=t-start_ms;
                    if(x>=0 && x<24)a[0]=14500;
                    if(x>=72 && x<96)a[0]=-12700;
                    if(x>=120 && x<136)a[0]=4500;
                }
                if(penc_motion_sample(&motion,a,t*1000)){
                    ++hits;
                    until=t+8;
                }
            }
            unsigned key=(t<until || (t>=200 && t<208)) ? DMC_SHAKE : 0;
            assert(penc_step(&fx,d,1000,key,t*1000000ULL,nullptr));
            if((t%8)==7){
                bool onset=fx.request!=0;
                if(onset){
                    ++requests;
                    assert(fx.request==(level?level:unsigned(PENC_STOP)));
                }
                int16_t pcm[256]={};
                bool playing=penc_mix(&fx,pcm,256,100);
                if(!level){
                    assert(!playing);
                    for(auto x:pcm)assert(x==0);
                }else if(onset){
                    assert(playing && fx.pos==256);
                    for(int i=PENC_FADE;i<256;i++)assert(pcm[i]==penc_karakara[i]*int(level)*112/200);
                    ++played;
                }
            }
        }
        assert(hits==4 && requests==4 && played==(level ? 4u : 0u));
        assert(d->g.ram[count]==base+((egg && godzilla)?0:4));
    }
    assert(d->restore(start));
}
static unsigned buttons(int ms,bool direct,bool godzilla){
    auto key=[ms](int start){return start<=ms && ms<start+115;};
    if(key(2500))return 2;
    if(key(3170))return 1;
    if(direct){
        if(key(3830))return 4;
    }else{
        if(key(4000)||key(5000))return 2;
        if(key(6000))return 1;
        if(key(6830))return 4;
    }
    if(key(88335)||(godzilla && key(91000))||key(91665)||key(92500)||key(170000))return 1;
    if(key(93335)||key(94165)||key(173000))return 2;
    if(ms>=96600 && ms<97350 && ms%150<10)return DMC_SHAKE;
    return 0;
}
static void empty_count(Dmc *d,unsigned count){
    assert(dmc_motion_listening(d) && d->g.ram[count]==0);
    assert(dmc_save(d,"train.sav")==DMC_OK);
    auto pic=screen(d),pc=dmc_pc(d);
    for(int t=96595;t<99800;t+=5)assert(dmc_step(d,5000,0));
    assert(!dmc_motion_listening(d) && d->g.ram[count]==0);
    assert(dmc_resume(d,"train.sav")==DMC_OK);
    assert(screen(d)==pic && dmc_pc(d)==pc && dmc_motion_listening(d));
}
// Native LOAD and CLOCK SET from a temporary copy of a cartridge
// containing a valid initial save. The replay below still tests RESET.
static void load_game(Dmc *d){
    d->capture(*d->save);
    for(int ms=3000;ms<9000;ms+=5){
        auto key=[ms](int start){return start<=ms && ms<start+115;};
        unsigned k=key(3500)?2:key(4500)?1:key(5250)?4:0;
        assert(dmc_step(d,5000,k));
    }
    assert(dmc_screen_on(d) && dmc_test_clock(d)>=3602);
    assert(d->g.ram[0xc9c]==(d->ed->calls==5 ? 4 : 0x1d));
    screen(d,"load");
    assert(d->restore(*d->save));
    std::printf("PASS %s native LOAD and clock set\n",d->ed->title);
}
static unsigned allocations;
static void *limited(size_t n){return ++allocations<=16?std::malloc(n):nullptr;}

int main(int argc,char **argv){
    assert(argc==3);
    const char *bios=argv[1],*image=argv[2];
    uint8_t header[65536];
    std::ifstream f(image,std::ios::binary);
    assert(f.read(reinterpret_cast<char*>(header),sizeof header));
    uint32_t fp=hash(header,sizeof header),word;
    std::memcpy(&word,header,4);
    assert(dmc_header(word,8388608) && dmc_is_penc(fp));
    Dmc *d=nullptr;
    assert(dmc_open(&d,image,image,fp,std::malloc,std::free)==DMC_BIOS && !d);
    assert(dmc_open(&d,image,bios,fp,std::malloc,std::free)==DMC_OK);
    const bool godzilla=d->ed->calls==4;
    unsigned shift=godzilla?0x68:0;
    const unsigned count=godzilla?0xdb4:d->ed->calls==5?0xd46:0xd41;
    auto ram=d->g.ram;
    bool direct=false;
    unsigned clock=0,frames=0,logo=0,egg=0,pet=0;
    unsigned predictions=0,acks=0;
    PencFeedback fx{};
    int64_t deadline=0;
    for(int ms=0;ms<176000;ms+=5){
        if(ms==2300)volume_test(d,godzilla);
        if(ms==3000){
            direct=!godzilla && ram[0xc9c+shift]==2;
            if(ram[0xc9c+shift]==1)load_game(d);
        }
        if(ms==96595)empty_count(d,count);
        if(ms==9000 || ms==96595)motion_test(d,count,godzilla,ms==9000);
        const unsigned k=buttons(ms,direct,godzilla);
        if(k==DMC_SHAKE)assert(dmc_motion_listening(d));
        assert(penc_step(&fx,d,5000,k,uint64_t(ms)*1000000,event));
        if(fx.request){
            assert(k==DMC_SHAKE && fx.request==2);
            ++acks;
            fx.request=0;
        }
        if(ms>=140000 && ms<170000 && !dmc_screen_on(d)){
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
        if(!(ms%25) && dmc_take_dirty(d))frames++;
        if(ms==1750)logo=screen(d,"logo");
        if(ms==3000)screen(d,"start");
        if(ms==9000){
            assert(dmc_motion_listening(d) && ram[0xc9c+shift]==3);
            if(godzilla)assert(ram[1]==0x8f && ram[4]==0x92);
            egg=screen(d,"egg");
        }
        if(ms==(godzilla?18000:81000)){
            assert(!dmc_motion_listening(d) && ram[0xc9c+shift]==4 && dmc_screen_on(d));
            pet=screen(d,"home");
            assert(pet!=egg && logo!=egg && pet!=logo);
        }
        if(ms==97500){
            assert(dmc_motion_listening(d) && ram[count]==5 && acks==5);
            screen(d,"count");
        }
        if(ms==100000)assert(!dmc_motion_listening(d) && ram[count]==5);
        if(ms==103500)screen(d,"action");
        if(ms==160000){
            assert(!dmc_screen_on(d) && !dmc_motion_listening(d));
            clock=dmc_test_clock(d);
        }
        if(ms==169000)assert(!dmc_screen_on(d) && dmc_test_clock(d)==clock+9);
        if(ms==172000)assert(dmc_screen_on(d) && ram[0xc9c+shift]==4);
        if(ms==175000)screen(d,"clock");
    }
    assert(predictions>500);
    assert(d->g.m_spi.m_n_pp && notes>30 && first==(godzilla?512u:3948u));
    auto view=screen(d),pc=dmc_pc(d),nv=hash(d->rom.nv,sizeof d->rom.nv);
    assert(dmc_save(d,"end.sav")==DMC_OK);
    dmc_restart(d);
    assert(nv==hash(d->rom.nv,sizeof d->rom.nv));
    assert(dmc_resume(d,"end.sav")==DMC_OK && pc==dmc_pc(d) && screen(d)==view);
    std::printf("PASS %-21s %08x/%08x/%08x pages=%u frames=%u notes=%u PenC volume=0/1/2 shakes=0/5 FX=egg+COUNT/0,1,2 sleep=9s wake save\n",
                dmc_title(fp),logo,egg,pet,dmc_pages(d),frames,notes);
    dmc_close(d);
    // An independent launch with 12 resident pages and the SD cache.
    // Check the complete state, including the SPI overlay, after replaying
    // the same 79.405 s from the mid-training checkpoint.
    assert(dmc_open(&d,image,bios,fp,limited,std::free)==DMC_OK && dmc_pages(d)==12);
    assert(dmc_resume(d,"train.sav")==DMC_OK);
    for(int ms=96595;ms<176000;ms+=5)assert(dmc_step(d,5000,buttons(ms,direct,godzilla)));
    assert(dmc_pc(d)==pc && screen(d)==view);
    d->capture(*d->save);
    Saved expected{};
    std::ifstream check("end.sav",std::ios::binary);
    assert(check.read(reinterpret_cast<char*>(&expected),sizeof expected));
    assert(!std::memcmp(&expected,d->save,sizeof expected));
    dmc_close(d);
    std::puts("PASS PenC SD cache: matching end state with 12 pages");
}
