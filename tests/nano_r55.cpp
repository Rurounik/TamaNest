// SPDX-License-Identifier: GPL-3.0-or-later
// Host regression for a user-supplied Blue Lock cartridge. Build from root:
// g++ -std=c++20 -O2 -Wno-subobject-linkage -Icomponents/dmc -Icomponents/dmc/compat tests/nano_r55.cpp components/dmc/isa/unsp_amalgam.cpp -o /tmp/check-nano
// Run /tmp/check-nano image.bin [day] (also try -DNANO_REFERENCE).
#include "nano.cpp"
#include "../main/nest_minute.h"
#include "../main/nano_input.h"
#include "../main/dmc_piezo.h"
#include <cassert>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <chrono>
#include <vector>

namespace {
std::string image,save;
uint64_t ticks,last_note;
U tone,changes,trace;
int blocks;
void *limited(size_t bytes){return ++blocks<=5?malloc(bytes):nullptr;}
void sink(uint64_t ns,U hz) {
    assert(last_note<=ns);
    last_note=ns;
    if(hz!=tone){
        tone=hz;++changes;
        trace=hash(&ns,sizeof ns,hash(&hz,sizeof hz,trace));
    }
}
U picture(Nano *n) {return hash(nano_pixels(n),2*SIDE*SIDE);}
struct Run {
    Nano *n;
    std::vector<U> frames;
    std::vector<H> mirror=std::vector<H>(SIDE*SIDE);
    void check_damage() {
        B l[SIDE],r[SIDE];
        const H *src=nano_pixels(n);
        if(nano_bounds(n,l,r)) {
            for(U y=0;y<SIDE;++y) {
                assert(l[y]<=SIDE && r[y]<=SIDE);
                for(U x=l[y];x<r[y];++x)mirror[y*SIDE+x]=src[y*SIDE+x];
            }
        } else std::copy_n(src,SIDE*SIDE,mirror.data());
        assert(std::equal(mirror.begin(),mirror.end(),src));
    }
    unsigned wakes=0,naps=0;
    explicit Run(bool low=false) {
        blocks=0;
        const char *err=nullptr;
        n=nano_open(image.c_str(),&err,low?limited:malloc,free);
        if(err)fprintf(stderr,"%s\n",err);
        assert(n && !err && (low==(n->rom.file!=nullptr)));
        ticks=last_note=tone=changes=0;
        trace=2166136261u;
    }
    ~Run(){nano_close(n);}
    void go(uint64_t us,unsigned key=0,bool nap=false) {
        while(us) {
            bool was=nano_asleep(n);
            U next=nap&&!key?nano_sleep_us(n):0;
            U slice=1000;
            if(next) {
                auto p=nest_plan(ticks,ticks+next,2);
                if(p.wake_us) {
                    slice=U(p.wake_us-ticks);
                    ++naps;
                }
            }
            if(slice>us)slice=U(us);
            while(slice) {
                U step=std::min(slice,U(1000000));
                if(!nano_step(n,step,key,ticks*1000,sink)) {
                    fprintf(stderr,"Fault at %06x, %llu us\n",nano_pc(n),(unsigned long long)ticks);
                    abort();
                }
                ticks+=step;us-=step;slice-=step;
                if(slice)assert(nano_asleep(n));
            }
            if(was && !nano_asleep(n))++wakes;
            if(nano_ready(n)) {
                check_damage();frames.push_back(picture(n));
                nano_posted(n);
                assert(!nano_ready(n));
            }
        }
    }
    void tap(unsigned key){go(95000,key);go(405000);}
    void state(U id) {
        if(n->s.ram[0x1f0]!=id)fprintf(stderr,"Expected %x, got %x, %llu us\n",
            id,n->s.ram[0x1f0],(unsigned long long)ticks);
        assert(n->s.ram[0x1f0]==id);
    }
    void start() {
        go(500000);
        if(n->s.ram[0x1f0]==1) {
            tap(1);tap(2);state(1);
            assert(n->s.ram[0x1f3]==1);
            tap(1);tap(2);
        }
        state(2);tap(2);tap(2);go(33500000);
        state(4);
        assert(changes>4);
    }
};
// Exercise the same edge queue as the panel worker against the live
// cartridge's input latch. One host step per millisecond, no touch calls.
void controls(bool live) {
    NanoButtons menu{};
    assert(!nb_enqueue(&menu,4,100000));
    assert(!nb_menu_due(&menu,2099999,2000));
    assert(nb_menu_due(&menu,2100000,2000));
    menu={};
    assert(!nb_enqueue(&menu,4,100000));
    assert(nb_enqueue(&menu,0,112000) && menu.events[0]==4);
    assert(nb_enqueue(&menu,0,113000) && menu.events[1]==0);
    assert(nb_enqueue(&menu,5,120000) && menu.events[2]==5);
    assert(!nb_menu_due(&menu,2300000,2000));
    for(unsigned training=0;training<3;training++) {
        Run r;
        r.start();
        r.tap(1);r.tap(1);r.tap(2);r.state(0x10);
        for(unsigned j=0;j<training;++j)r.tap(1);
        r.tap(2);
        r.go(live?9000000:3200000);r.state(0x11+training);
        NanoButtons pad{};
        pad.shown=nano_lift_cue(r.n);
        unsigned now=0,delay=0,total=0,count=0;
        // A tap can fall entirely inside a ROM draw routine. Check both
        // edges as soon as they arrive and the guest latch at its own scan.
        unsigned started[31]{},expect[31]{},sent=0;
        bool prev=false;
        auto send=[&](unsigned key,unsigned ms) {
            started[sent]=now;
            expect[sent++]=key==1?0x200:key==2?0x40:0x400;
            for(unsigned t=0;t<ms;t++,now++) {
                nb_set_training(&pad,nano_training(r.n));
                unsigned raw=t<8?key:0;
                bool queued=nb_enqueue(&pad,raw,ticks);
                assert(queued==(t==0 || t==8));
                unsigned held=nb_level(&pad,r.n);
                r.go(1000,held);
                unsigned latch=r.n->s.ram[0x1ec];
                bool down=latch!=0 && latch!=0xffff;
                if(down && !prev) {
                    assert(count<sent && latch==expect[count]);
                    unsigned elapsed=now-started[count]+1;
                    delay=std::max(delay,elapsed);
                    total+=elapsed;
                    ++count;
                }
                prev=down;
            }
        };
        for(unsigned i=0;i<30;i++) {
            // In weights, A is exercised separately against actual cues.
            send(training==2 || (i/3)%2?2:1,65+(i*7)%20);
            assert(pad.wr==2*(i+1) && sent-count<=2);
        }
        assert(nano_training(r.n));
        send(4,450);
        assert(count==31 && !nano_training(r.n) && delay<=180);
        assert(!pad.pending && !pad.level && pad.wr==pad.rd);
        printf("Training %u %s, %u/31 taps of 8 ms, latch mean %.2f ms, max %u ms\n",
               training+1,live?"active":"entry",count,double(total)/count,delay);
    }
}
// Follow the cartridge's own dispatcher and layers. All actions start
// from a normal boot, without changing the guest clock, RAM or score.
void enter_game(Run &r,unsigned game) {
    r.start();
    r.tap(1);r.tap(1);r.tap(2);r.state(0x10);
    for(U i=0;i<game;++i)r.tap(1);
    r.tap(2);r.state(0x11+game);
}

void feints() {
    Run r;
    enter_game(r,1);
    auto p=r.n->s.ram;
    U count=0,rounds=0,last=0,board=0,poses[3]{},first=0;
    bool hit=false;
    for(U ms=0;ms<31500;++ms) {
        U key=0;
        // Answer the first AA, then let the next command list expire.
        if(rounds==1 && ms>=board+85 && ms<board+445 && (ms-board-85)%300<60)key=1;
        auto size=r.frames.size();
        r.go(1000,key);
        if(size==r.frames.size())continue;
        if(p[0x1f4]==2) {
            // 1f3 can already point at the list on the final crossing.
            assert(p[0x25a]==count);
            U x=p[0x354],slot=count==0?1:(count&1)?2:0;
            assert(x==slot*24 && p[0x356]==30);
            U pic=r.frames.back();
            if(!rounds && poses[slot])assert(pic==poses[slot]);
            if(!rounds)poses[slot]=pic;
            if(count)assert(ms-last>75);
            ++count;last=ms;
        } else if(p[0x1f4]==3) {
            assert(count==1u+p[0x25a] && count>=3 && ms>last+75);
            if(!rounds) {
                first=count+1;
                assert(poses[0]!=poses[1] && poses[1]!=poses[2] && poses[0]!=poses[2]);
                assert(p[0x354]<=48 && r.frames.back()!=poses[p[0x354]/24]);
            }
            ++rounds;board=ms;count=0;
        } else if(rounds==1 && p[0x1f4]==4 && p[0x258]==2 && p[0x25c])hit=true;
        if(rounds==3)break;
    }
    assert(rounds==3 && hit);
    printf("Feints: %u complete rounds to the list, %u frames in first, successful AA OK\n",rounds,first);
}

void football() {
    Run r;
    enter_game(r,0);
    auto p=r.n->s.ram;
    U measured=0;
    U seen=0,route=0,step=0,previous=0,samples=0,begin=0,segment=0;
    for(U ms=0;ms<38500;++ms) {
        auto size=r.frames.size();
        r.go(1000);
        if(p[0x1f4]!=2 || p[0x1f3]!=2){step=0;continue;}
        U index=p[0x259],now=p[0x257];
        assert(index<8);
        if(now!=step) {
            // 20d791 reloads this table, indexed by trajectory.
            U ticks_per_move=r.n->code[0x1d5a+index];
            assert(ticks_per_move==7 || ticks_per_move==10 || ticks_per_move==13);
            if(step && route==index && now==step+1) {
                U delta=(ms-previous)*1000,base=ticks_per_move*PERIOD;
                assert(delta+1500>=base && delta<=base+2*PERIOD+1500);
                ++samples;seen|=1u<<ticks_per_move;
            }
            route=index;step=now;previous=ms;
        }
        if(r.frames.size()!=size) {
            auto ball=nano_ball(r.n);
            if(ball.ticks) {
                assert(ball.index==now && ball.path==index && ball.ticks==r.n->code[0x1d5a+index]);
                measured|=1u<<ball.ticks;
            }
        }
        if(index==1 && r.frames.size()!=size) {
            if(p[0x36a]==1 && int16_t(p[0x36c])==-3)begin=ms;
            if(begin && p[0x36a]==43 && p[0x36c]==39)segment=ms-begin;
        }
    }
    assert(seen==((1u<<7)|(1u<<10)|(1u<<13)) && measured==seen && samples>=90);
    assert(segment>=1080 && segment<=1170);
    printf("Football: %u movements at all three reloads, left arc (7 intervals) %u ms\n",samples,segment);
}

void weights(bool play) {
    Run r;
    enter_game(r,2);
    NanoButtons pad{},stale{};
    nb_set_training(&pad,true);
    auto p=r.n->s.ram;
    unsigned next=0,ack=0,shown_at=0,windows=0,last=0,score=0,hidden=0;
    bool finished=false,stale_test=false;
    U visible=0,blank=0;
    pad.shown=NANO_LIFT_CLOSED;
    for(U ms=0;ms<24000;++ms) {
        if(ms==ack && next && next!=pad.shown) {
            pad.shown=next;shown_at=ms;
            if(next>NANO_LIFT_CLOSED) {
                ++windows;
                if(windows==1) {
                    stale.shown=next;
                    assert(nb_enqueue(&stale,1,ticks) && nb_enqueue(&stale,0,ticks+1));
                }
                if(windows==2) {
                    assert(nb_level(&stale,r.n)==0);
                    stale_test=true;
                }
            }
        }
        U age=ms-shown_at;
        // Start a hold in each invisible phase. Keep it into the next
        // cue in the negative run. Also try taps during panel latency.
        bool open=pad.shown>NANO_LIFT_CLOSED;
        unsigned raw=0;
        if(!open) {
            if(ms>7100)raw=age%100<20 || (!play && age>300) || (ack>ms && next>1);
            if(raw)++hidden;
        } else if(play)raw=age/130<4 && age%130>=30 && age%130<38;
        else raw=age<90;
        bool queued=nb_enqueue(&pad,raw,ticks);
        if(!open && raw)assert(!queued || !(pad.previous&1));
        unsigned keys=nb_level(&pad,r.n);
        if(keys&1)assert(open && play && nano_lift_cue(r.n)==pad.shown);
        auto size=r.frames.size();
        r.go(1000,keys);
        if(windows && p[0x1f4]==2 && p[0x256]>score) {
            assert(open && score+1==p[0x256] && play);
            score=p[0x256];
        }
        if(size==r.frames.size())continue;
        if(p[0x1f4]==3) {
            assert(p[0x204]==(play?0x19:0x1b)); // ROM result animation
            finished=true;break;
        }
        next=nano_lift_cue(r.n);
        ack=ms+15; // retain the previous cue until delivery
        if(p[0x1f4]==2) {
            // Check the actual panel corner, including the early removal
            // of A at ten presses, independently of the descriptor.
            U tile=0;
            for(U y=0;y<28;++y)tile=hash(nano_pixels(r.n)+y*SIDE+96,32*2,tile);
            U &sample=next>1?visible:blank;
            if(!sample)sample=tile;
            assert(tile==sample);
            if(next>1){assert(next>=last);last=next;}
        }
    }
    assert(finished && visible!=blank && windows==10 && stale_test && hidden);
    assert(play?score>=30:score==0);
    printf("Weights: %u prompts, %s %u points, stale edge rejected\n",
        windows,play?"timed presses":"hidden presses and holds",score);
}


void buzzer() {
    // Isolated steady-state tones only. Check the measured response of
    // the generated waveform independently of the board's loudspeaker.
    for(unsigned hz:{2960u,3136u}) {
        DmcPiezo osc{};
        unsigned crosses=0;
        int previous=0;
        for(unsigned i=0;i<33000;i++) {
            int v=dc_piezo_sample(&osc,hz|DC_NANO_PROFILE,32000,10000);
            assert(v>=-30000 && v<=30000);
            if(i>=1000 && v>0 && previous<=0)++crosses;
            previous=v;
        }
        unsigned target=hz==2960?2972:3149;
        assert(crosses+1>=target && crosses<=target+1);
        for(unsigned i=0;i<32;i++)dc_piezo_sample(&osc,0,32000,10000);
        assert(!osc.env && !dc_piezo_sample(&osc,0,32000,10000));
    }
    puts("Nano PWM output frequency and release OK");
}

// Full food and mood select the passing animation and the face on C.
// Detect the actual two black transitions. No PC, picture replacement
// or artificial timeout in the emulator is involved.
void portrait(bool delayed) {
    Run r;
    r.start();
    for(unsigned i=0;i<8;i++) {
        r.tap(1);r.tap(2);
        if(i&1)r.tap(1);
        r.tap(2);r.go(7000000);
        for(unsigned j=0;j<4 && r.n->s.ram[0x1f0]!=4;j++)r.tap(4);
        r.state(4);
    }
    NanoButtons pad{};
    uint64_t begin=ticks,black=0,face=0;
    unsigned count=0;
    while(ticks<begin+8500000) {
        auto size=r.frames.size();
        nb_enqueue(&pad,ticks-begin<8000?4:0,ticks);
        r.go(1000,nb_level(&pad,r.n));
        if(size==r.frames.size())continue;
        auto pixels=nano_pixels(r.n);
        if(std::any_of(pixels,pixels+SIDE*SIDE,[](H v){return v!=0;})) {
            if(black) {
                ++count;face=ticks;
                if(delayed && count==10) {
                    // A delayed panel must not fast-forward the foreground.
                    auto scans=nano_scans(r.n),before=picture(r.n);
                    assert(nano_wait(r.n,95000,ticks*1000,sink));
                    ticks+=95000;
                    assert(scans==nano_scans(r.n) && before==picture(r.n));
                }
            }
            continue;
        }
        if(!black){black=ticks;continue;}
        assert(count==10);
        uint64_t full=ticks-black,visible=ticks-face;
        assert(full>=5000000 && full<=5350000);
        assert(visible>=1000000 && visible<=1250000);
        if(delayed)assert(visible>=1130000);
        printf("C %s: %u poses, black to black %u ms, face %u ms\n",
            delayed?"with 95 ms stall":"normal",count,U(full/1000),U(visible/1000));
        return;
    }
    assert(false && "missing portrait");
}

void timebases() {
    Run r;
    r.go(500000);
    r.go(40000,1);
    assert(!nano_pwm_us(r.n));
    r.go(460000);
    U active=0;
    for(unsigned i=0;i<160;i++) {
        r.go(1000,i<80?2:0);
        auto duration=nano_pwm_us(r.n);
        assert(duration<=128000);
        if(duration) {
            ++active;
            assert(tone && duration<=30000);
        }
    }
    assert(active>=110);
    Run q;
    q.start();
    q.go(400000);
    while(!q.n->s.quiet)q.go(1000);
    auto &s=q.n->s;
    assert(s.io[0x53]&1);
    U half=s.ram[0x1f8],scans=nano_scans(q.n),phase=s.phase;
    assert(nano_wait(q.n,HALF,ticks*1000,sink));
    ticks+=HALF;
    assert(s.phase==phase && nano_scans(q.n)==scans);
    assert(s.ram[0x1f8]==half+1);
    puts("Nano PWM deadline and separate standby clock OK");
}


void standby_buttons() {
    Run r;
    r.start();
    for(unsigned i=0;i<80 && !nano_asleep(r.n);++i)r.go(1000000);
    assert(nano_asleep(r.n) && r.n->cpu.pc()==0xc7c);
    assert(r.n->s.io[0xc]==0xffbf);
    assert(nano_save(r.n,save.c_str()));
    for(U key=0;key<8;++key)for(unsigned forced=0;forced<2;++forced) {
        assert(nano_load(r.n,save.c_str()));
        // On the second pass bypass the host key filter. The cartridge
        // at 0xc7c must independently reject A and C without B.
        if(forced)r.n->s.sleeping=0;
        auto prior=r.frames.size();
        r.go(155000,key);r.go(300000);
        bool wake=(key&2)!=0;
        assert(nano_asleep(r.n)!=wake);
        assert((r.frames.size()>prior)==wake && !!r.n->s.display.visible==wake);
        r.state(wake?4:0x15);
    }
    puts("Standby: 8 combinations through host and guest, B required for button wake");
}

void continuation() {
    Run r;
    r.go(400000);
    if(r.n->s.ram[0x1f0]!=1)return;
    r.tap(2);r.state(2);
    r.tap(2);r.tap(2);r.go(60000000);
    assert(nano_asleep(r.n) && nano_sleep_us(r.n)>0);
    assert(nano_save(r.n,save.c_str()));
    nano_reset(r.n);
    assert(nano_load(r.n,save.c_str()) && nano_asleep(r.n));
    r.tap(2);assert(!nano_asleep(r.n));
    puts("CONTINUE / resume a sleeping save / B wake OK");
}
std::vector<U> play(bool low) {
    Run r(low);
    r.start();
    r.tap(1);r.state(0xe);
    r.tap(4);r.state(4);
    r.tap(2);assert(r.n->s.ram[0x1f3]==1);
    r.tap(5);r.state(5);
    r.tap(2);r.tap(2);r.state(4);
    r.tap(2);r.go(500000);
    r.tap(1);r.state(0xe);
    r.tap(2);r.state(0xf);
    r.tap(1);r.tap(2);r.go(5000000);r.tap(4);
    if(r.n->s.ram[0x1f0]==0xe)r.tap(4);
    r.state(4);
    r.tap(1);r.tap(1);r.tap(2);r.state(0x10);
    r.tap(2);r.state(0x11);
    r.go(3200000);
    assert(nano_save(r.n,save.c_str()));
    size_t saved=r.frames.size();
    for(int i=0;i<12;i++){r.tap(i%2?2:1);r.go(500000);}
    auto end=r.frames.size();
    U check=hash(r.n->s.ram,sizeof r.n->s.ram);
    assert(end>saved+3);
    nano_reset(r.n);
    assert(nano_load(r.n,save.c_str()));
    // A load also offers the previously published frame to a fresh panel.
    r.check_damage();nano_posted(r.n);
    for(int i=0;i<12;i++){r.tap(i%2?2:1);r.go(500000);}
    assert(r.frames.size()-end==end-saved);
    assert(std::equal(r.frames.begin()+saved,r.frames.begin()+end,r.frames.begin()+end));
    assert(check==hash(r.n->s.ram,sizeof r.n->s.ram));
    assert(changes>20);
    auto nv=hash(r.n->rom.nv,sizeof r.n->rom.nv);
    FILE *f=fopen(save.c_str(),"r+b");assert(f);
    assert(fseek(f,-1,SEEK_END)==0);int b=fgetc(f);
    assert(b>=0 && fseek(f,-1,SEEK_END)==0 && fputc(b^1,f)!=EOF && !fclose(f));
    assert(!nano_load(r.n,save.c_str()));
    std::filesystem::resize_file(save,100);
    assert(!nano_load(r.n,save.c_str()));
    assert(check==hash(r.n->s.ram,sizeof r.n->s.ram));
    assert(nv==hash(r.n->rom.nv,sizeof r.n->rom.nv));
    printf("Input / food / training / save / damaged snapshot OK, %zu frames, %u oscillator edges\n",
           r.frames.size(),changes);
    return r.frames;
}
void day(bool nap) {
    Run r;
    r.start();
    r.go(86400000000ull,0,nap);
    static std::vector<U> baseline;
    static U ram,nv,notes,timing;
    U a=hash(r.n->s.ram,sizeof r.n->s.ram),b=hash(r.n->rom.nv,sizeof r.n->rom.nv);
    printf("24 h %s, %zu frames, RAM %08x overlay %08x, %u edges, %u naps\n",
        nap?"deferred":"continuous",r.frames.size(),a,b,changes,r.naps);
    if(!nap){baseline=r.frames;ram=a;nv=b;notes=changes;timing=trace;}
    else assert(baseline==r.frames && ram==a && nv==b && notes==changes && timing==trace && r.naps>0);
}
}
int main(int argc,char **argv) {
    namespace fs=std::filesystem;
    if(argc<2){fprintf(stderr,"check-nano image.bin [day]\n");return 2;}
    image=argv[1];
    auto dir=fs::temp_directory_path()/("nano-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    assert(fs::create_directory(dir));
    save=(dir/"state.nano.sav").string();
    controls(false);
    controls(true);
    feints();
    football();
    weights(false);weights(true);
    buzzer();
    timebases();
    portrait(false);
    portrait(true);
    standby_buttons();
    continuation();
    auto frames=play(false);
    assert(frames==play(true));
    {
        Run r;
        memset(r.n->rom.nv,255,sizeof r.n->rom.nv);
        nano_reset(r.n);
        r.go(500000);r.state(2);
        puts("Blank player sectors OK");
    }
    if(argc>2 && std::string(argv[2])=="day"){day(false);day(true);}
    fs::remove(save);fs::remove(dir);
}
