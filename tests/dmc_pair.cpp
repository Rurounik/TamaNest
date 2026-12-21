// SPDX-License-Identifier: GPL-3.0-or-later
// Two complete cartridge emulators. Replay real inputs, wait for evolution,
// then run the production radio workers on a deterministic virtual clock.
#include "dmc.cpp"
#include "dmc_keys.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#include <fstream>
#include <deque>
#include <cstring>
extern "C" {
#define DECL(side) \
 void side##_station_poll(unsigned,bool,unsigned); \
 void side##_station_receive(const uint8_t*,unsigned); \
 void side##_station_quiet(); \
 void side##_station_check(unsigned); \
 unsigned side##_station_starts(); \
 unsigned side##_port_keys(unsigned,int64_t); \
 unsigned side##_port_tick(Dmc*,int64_t,bool)
DECL(a);
DECL(b);
#undef DECL
}
struct Host {
    void (*poll)(unsigned,bool,unsigned);
    void (*input)(const uint8_t*,unsigned);
    void (*quiet)();
    void (*check)(unsigned);
    unsigned (*starts)();
    unsigned (*keys)(unsigned,int64_t);
    unsigned (*bridge)(Dmc*,int64_t,bool);
};
static Host radio[2]={
    {a_station_poll,a_station_receive,a_station_quiet,a_station_check,a_station_starts,a_port_keys,a_port_tick},
    {b_station_poll,b_station_receive,b_station_quiet,b_station_check,b_station_starts,b_port_keys,b_port_tick}
};
static Dmc* open_game(const char* image,const char* bios){
    std::ifstream f(image,std::ios::binary);
    uint8_t header[65536];
    assert(f.read((char*)header,sizeof header));
    Dmc *d=nullptr;
    assert(dmc_open(&d,image,bios,hash(header,sizeof header),std::malloc,std::free)==DMC_OK);
    return d;
}
static void step(Dmc*d,int ms,int keys=0){
    for(int t=0;t<ms;t+=5)assert(dmc_step(d,5000,keys));
}
// All writes are to disposable guest state. No ROM patches or stat edits.
static void keys(Dmc*d,std::string s,int gap=600){
 for(char k:s){step(d,115,k=='a'?1:k=='b'?2:k=='c'?4:0);step(d,gap-115,0);}
}
static void timepass(Dmc*d,int secs){
 for(int i=0;i<secs*10;i++)assert(dmc_step(d,100000,0));
 if(!dmc_screen_on(d)){step(d,115,1);step(d,1000);}
}
static void raise_pet(Dmc*d){
 bool existing=d->ed->prefix==0xc0f1c9a2u||d->ed->prefix==0xe05f1c5cu||d->ed->prefix==0xd6171aa0||d->ed->calls==5;
 keys(d,std::string(existing?"..babb":"..b")+"aaaaaaaaaac..........",400);
 timepass(d,22200);
 keys(d,"aaaaab..........aaaaaaab........aaabb.....");
 keys(d,"c...aaaaaaab........aabbb...");
 keys(d,"cc...aabb.b.b.b.b.b.b.b.b.b.b.b.b.b.b.b.b.b.cc.....");
 timepass(d,3200);
 keys(d,"aaaab.b...");
 keys(d,"cc....aabb.b.b.b.b.b.b.b.b.b.b.b.b.b.b.cc....");
 for(int i=0;i<9;i++){
   timepass(d,3500);
   keys(d,"....aaaaab................");
 }
 timepass(d,23400);
}
static void debug_command(Dmc *d,bool roll){
    assert(dmc_debug_screen(d));
    DcChords c{};
    DcHostKeys host{};
    int64_t now=1000;
    auto press=[&](int ms,unsigned raw){
        for(int t=0;t<ms;t+=5,now+=5000){
            uint8_t k=dc_chord_keys(&c,dmc_key_mode(d),dc_game_keys(&host,raw,now),now);
            assert(!(k&DMC_SETTINGS));
            step(d,5,k);
        }
    };
    press(15,1); press(15,3); press(155,7);
    assert(dmc_key_mode(d)==DMC_KEYS_DEBUG);
    if(!roll){press(15,3);press(150,0);press(30,2);}
    press(225,6);press(10,2);press(200,0);
}
static void check_sprite(Dmc *d){
    uint16_t pixels[48*48];
    uint8_t w,h;
    assert(dmc_pet(d,pixels,0xf81f,&w,&h) && w && h && w<=48 && h<=48);
    unsigned count=0;
    for(int i=0;i<w*h;i++){
        assert(pixels[i]!=0x07e0);
        count+=pixels[i]!=0xf81f;
    }
    assert(count>16 && count<48*48);
}
static void native_timer(Dmc *d){
    const auto m=layout(*d->ed);
    auto r=d->g.ram;
    const auto from=r[m.pet+4];
    check_sprite(d);
    keys(d,d->ed->pendulum || d->ed->calls==2 || d->ed->calls==3 ? "abb":"ab");
    assert(r[m.home]==m.status);
    const auto saved=r[d->c.debug_jumper],power=r[d->c.debug_power];
    r[d->c.debug_jumper]&=~1u; // simulate the physical jumper being open
    debug_command(d,false);
    assert(r[d->c.debug_jumper]==(saved&~1u) && r[d->c.debug_power]==power);
    r[d->c.debug_jumper]=saved;
    assert(r[m.home]==(d->ed->pendulum?50:d->ed->calls==3?60:39));
    check_sprite(d); // the status page must not replace the current pet
    keys(d,"abb");  // TIMER > GROWTM > SET
    step(d,130,5);step(d,470); // native A+C sets the selected timer to zero
    keys(d,"b");
    assert(!r[m.pet+20]);
    keys(d,d->ed->pendulum || d->ed->calls==3 ? "cccc":"ccc");
    for(int t=0;t<25000 && (r[m.home]!=4 || r[m.pet+m.flag]);t+=5)step(d,5);
    step(d,1000);
    assert(r[m.home]==4 && !r[m.pet+m.flag] && from!=r[m.pet+4]);
    check_sprite(d);
}
static void prepare(Dmc *d,const std::string &path,bool debug){
    if(debug){
        bool existing=d->ed->prefix==0xc0f1c9a2u||d->ed->prefix==0xe05f1c5cu||d->ed->prefix==0xd6171aa0||d->ed->calls==5;
        keys(d,std::string(existing?"..babb":"..b")+"aaaaaaaaac..........",400);
        timepass(d,88);
        step(d,1000);
        assert(dmc_save(d,(path+".baby").c_str())==DMC_OK);
        for(bool held:{false,true}){
            auto clock=dmc_test_clock(d);
            auto power=d->g.ram[d->c.debug_power];
            d->g.ram[d->c.debug_jumper]&=~1u;
            debug_command(d,held);
            step(d,1100);
            assert(dmc_test_clock(d)>clock && dmc_test_clock(d)-clock>=60);
            assert(d->g.ram[d->c.debug_power]==power);
            assert(dmc_resume(d,(path+".baby").c_str())==DMC_OK);
        }
        assert(dmc_sync_clock(d,12*3600+34*60+56));
        assert(dmc_test_clock(d)==12*3600+34*60+56);
        assert(dmc_resume(d,(path+".baby").c_str())==DMC_OK);
        native_timer(d);native_timer(d);
    }else raise_pet(d);
    const bool pen=d->ed->pendulum,xros=d->ed->calls==3;
    if(pen||xros){
        if(pen){
            assert(dmc_save(d,(path+".young").c_str())==DMC_OK);
            // Provide food and care until the native JOGRES menu unlocks.
            if(debug)native_timer(d);
            else for(int i=0;i<25;i++){
                timepass(d,3500);
                keys(d,"...aaaaab........cc..");
                keys(d,"aaaaaaab......cc...");
                keys(d,"aabb.b.b.b.b.b.b.b.b.b.b.b.b.b.cc....");
                if(i%4==0)keys(d,"aabab.b.b.b.b.cc....");
            }
            keys(d,"aaaababab.....");
            assert(dmc_pins(d).service==DMC_PORT_JOGRES);
            assert(dmc_save(d,(path+".jog").c_str())==DMC_OK);
            assert(dmc_resume(d,(path+".young").c_str())==DMC_OK);
        }
        if(debug){
            keys(d,"aabb.....cc....");
            auto v=dmc_meters(d);
            assert(v.valid && v.food==1 && !v.strength);
        }else{
            keys(d,xros?"aaaaab.........c.c..":"aaaab..c..c..");
            keys(d,"aabb.b.b.b.b.b.b.b.b.b.b.b.b.b.b.b.b.b.b.b.b.b.b.b.b.cc....");
            keys(d,"aabab.b.b.b.b.b.b.b.b.b.b.b.b.b.b.b.b.b.b.b.b.b.b.b.b.b.cc....");
        }
        assert(dmc_save(d,(path+".home").c_str())==DMC_OK);
        keys(d,xros?"aaaababb.................":"aaaabbabb..............");
        assert(dmc_pins(d).service==(pen?DMC_PORT_PEN:DMC_PORT_XROS));
        assert(dmc_save(d,(path+".pen").c_str())==DMC_OK);
        assert(dmc_resume(d,(path+".home").c_str())==DMC_OK);
    }
    keys(d,pen?"aaaabbabab.b.b..":xros?"aaaababab...":"aaaab..ab.");
    assert(dmc_pins(d).service==DMC_PORT_COLOR);
    assert(dmc_save(d,(path+".battle").c_str())==DMC_OK);
    std::printf("Ready %s\n",d->ed->title);
}

static unsigned now_ms,delay_ms=13,rate=2;
struct Flight{int to;unsigned time;std::vector<uint8_t> bytes;};
static std::deque<Flight> transit;
static unsigned seen[2][128],dropped,ackdrops;
static std::vector<unsigned> turns;
static bool loss=true;
static unsigned offline_from,offline_until;
static unsigned session_id[2];
extern "C" int station_send(int side,const uint8_t *data,unsigned n){
    assert(n>=18 && (data[2]=='D'||data[2]=='P'||data[2]=='W'||data[2]=='J'));
    if(now_ms>=offline_from && now_ms<offline_until)return 1;
    unsigned id=0;
    std::memcpy(&id,data+6,sizeof id);
    if(session_id[side]!=id){
        session_id[side]=id;
        std::memset(seen[side],0,sizeof seen[side]);
    }
    const auto seq=unsigned(data[14])+(unsigned(data[15])<<8);
    if(n>18){
        assert(data[4]==4 && seq<128);
        assert((n==34 && data[18]==0x44 && data[19]==0x47) ||
               (n==19 && (data[18]==0xf8 || data[18]==0xf9)));
        if(!seen[side][seq]++){
            if(n==34)turns.push_back(data[22]);
            if(loss){dropped++;return 1;}
        }
    }else if(loss && data[4]==5 && data[16]>0 && ackdrops<2){ackdrops++;return 0;}
    Flight f{1-side,now_ms+delay_ms,std::vector<uint8_t>(data,data+n)};
    transit.push_back(f);
    if(n>18 && loss)transit.push_back(f);
    return 0;
}
static void network(){
    while(!transit.empty() && transit.front().time<=now_ms){
        auto f=transit.front();transit.pop_front();
        radio[f.to].input(f.bytes.data(),(unsigned)f.bytes.size());
    }
    for(auto &r:radio)r.poll(now_ms,false,rate);
}

static void capture(Dmc *d,const char *dir,unsigned side,unsigned ms){
    std::string name=std::string(dir)+"/"+char('a'+side)+std::to_string(ms)+".ppm";
    FILE *f=std::fopen(name.c_str(),"wb");assert(f);
    std::fprintf(f,"P6\n96 96\n255\n");
    for(int y=0;y<DMC_HEIGHT;y++)for(int x=0;x<DMC_WIDTH;x++){
        unsigned c=dmc_screen(d)[y*DMC_PITCH+x];
        std::fputc((c>>11)*255/31,f);std::fputc(((c>>5)&63)*255/63,f);std::fputc((c&31)*255/31,f);
    }
    assert(!std::fclose(f));
}
// Read the two state variables which drive BATTLE and the following
// animation. Packet counts alone would miss a native rejection.
static bool accepted(Dmc*d,unsigned service){
    const auto &e=*d->ed;
    unsigned base=e.pendulum ? (e.calls==4 ? 0xd04:0xc9c) :
                  e.calls==3 ? 0xd08 : e.calls==2 ? 0xc9d : e.calls==1 ? 0xc91 : 0xc88;
    auto p=d->g.ram+base;
    if(service==DMC_PORT_JOGRES)return p[0]==34; // native evolution animation
    if(service==DMC_PORT_PEN)return p[0]==15 && p[2]==5;
    if(service==DMC_PORT_XROS)return p[0]==18 && p[2]==6;
    if(e.pendulum)return p[0]==16 && p[2]==3;
    if(e.calls==3)return p[0]==17 && p[2]==3;
    return p[0]==11 && p[2]==4;
}
// Reject malformed records before touching the native receiver.
static void check_rejection(Dmc *d){
    const auto port=dmc_pins(d);
    assert(port.ready);
    uint16_t original[4096];
    std::memcpy(original,d->g.ram,sizeof original);
    uint8_t bad[DMC_PACKET]={0x44,0x47,0x43,0x4c};
    if(port.service==DMC_PORT_PEN || port.service==DMC_PORT_JOGRES){
        bad[2]=0x70;bad[3]=0x44;bad[4]=port.service==DMC_PORT_PEN ? 16:20;
    }else if(port.service==DMC_PORT_XROS){bad[2]=0x58;bad[3]=0x57;bad[4]=32;}
    assert(!dmc_contact_write(d,port.service,bad)); // invalid checksum
    bad[4]=0x7f;
    unsigned sum=0;
    for(int i=0;i<14;i+=2)sum+=bad[i]+256u*bad[i+1];
    bad[14]=uint8_t(sum);bad[15]=uint8_t(sum>>8);
    assert(!dmc_contact_write(d,port.service,bad)); // valid checksum, wrong command
    assert(!std::memcmp(original,d->g.ram,sizeof original));
}
static void check_restore(Dmc *d){
    // Save in host memory after the original sequence, advance, then restore.
    const auto pc=dmc_pc(d);
    d->capture(*d->save);
    step(d,250);
    assert(d->restore(*d->save));
    assert(dmc_pc(d)==pc && !dmc_pins(d).service);
    assert(!std::memcmp(d->save->nv,d->rom.nv,sizeof d->save->nv));
    assert(!std::memcmp(d->save->ram,d->g.ram,sizeof d->save->ram));
}
static void match(Dmc* (&b)[2],std::string test,const char *dir){
    const bool clash=test=="clash",bad=test=="mismatch",cancel=test=="cancel";
    const bool reverse=test=="reverse";
    const unsigned port=dmc_pins(b[0]).service;
    const bool jog=port==DMC_PORT_JOGRES;
    assert(port && dmc_pins(b[1]).service);
    assert(bad==(port!=dmc_pins(b[1]).service));
    if(test=="clean"){
        loss=false;rate=1;delay_ms=2;
        for(auto *d:b)check_rejection(d);
    }
    if(test=="lag"){delay_ms=35;rate=4;}
    if(test=="late")offline_until=1200;
    if(test=="expired")offline_until=2100;
    if(test=="rejoin"){offline_from=345;offline_until=1900;}
    unsigned result[2]={},when[2]={};
    for(now_ms=0;now_ms<((dir||test=="clean")?42000u:offline_until+3650u);now_ms++){
        network();
        for(unsigned i=0;i<2;i++){
            const unsigned slice=i?3:5;
            if(now_ms%slice)continue;
            unsigned key=0;
            if(!cancel && (clash||i==unsigned(reverse)||bad) && now_ms>=185 && now_ms<295)key=2;
            if(offline_until>=1900 && !i && now_ms>=2540 && now_ms<2650)key=2;
            if(offline_until>=1900 && now_ms==2500)assert(turns.empty());
            if((bad||cancel)&&now_ms>=900+160*i&&now_ms<1010+160*i)key=4;
            if(dir && now_ms%750==0)capture(b[i],dir,i,now_ms);
            auto &r=radio[i];
            int64_t us=now_ms*1000LL;
            assert(dmc_step(b[i],slice*1000,r.keys(key,us)));
            result[i]=r.bridge(b[i],us,now_ms>=10+i*22);
            if(!when[i] && accepted(b[i],port))when[i]=now_ms;
        }
    }
    for(unsigned i=0;i<2;i++){
        const bool short_jogres=jog && turns.size()==2;
        assert(result[i]==((bad||cancel)?0u:short_jogres?0x101u:0x202u));
        const unsigned starts=test=="rejoin"?2:1;
        assert(radio[i].starts()==starts);
        radio[i].quiet();
        if(test=="clean")check_restore(b[i]);
        if(bad||cancel)assert(!when[i]);
        else{assert(when[i]);radio[i].check(starts);}
    }
    if(test=="late")assert(when[0]>1200 && when[1]>1200);
    if(offline_until>=1900)assert(when[0]>2540 && when[1]>2540);
    if(bad||cancel)assert(turns.empty());
    else{
        const unsigned first=port=='D'?0:port=='P'?16:jog?20:32;
        assert(turns.size()==4 || (jog && turns.size()==2));
        for(unsigned j=0;j<turns.size();j++)assert(turns[j]==first+j);
        if(loss)assert(dropped>=turns.size()+2 && ackdrops==2);
    }
    std::printf("PASS %s | %s | %s | %c | %u %u ms | drops %u ACK %u records %zu\n",
        b[0]->ed->title,b[1]->ed->title,test.c_str(),port,when[0],when[1],dropped,ackdrops,turns.size());
}
int main(int argc,char**argv){
    assert(argc==5 || argc==8 || argc==9);
    auto left=open_game(argv[2],argv[3]);
    if(argc==5)prepare(left,argv[4],!strcmp(argv[1],"debug"));
    else{
        auto right=open_game(argv[5],argv[6]);
        Dmc* guests[]={left,right};
        for(int i=0;i<2;i++){
            auto name=argv[4+3*i];
            assert(std::ifstream(name).good());
            assert(dmc_resume(guests[i],name)==DMC_OK);
        }
        match(guests,argv[1],argc==9?argv[8]:nullptr);
        dmc_close(right);
    }
    dmc_close(left);
}
