// SPDX-License-Identifier: GPL-3.0-or-later
// All intervals in microseconds. budget counts frames with up to 50 ms
// of work excluding sleep. within50 counts actual intervals up to 50 ms.
// Use digivice_pacing.py to include a panel sink on the host.
// Wall clock probe for a supplied Digivice cartridge and its own checkpoint.
// Build from the repository root, without -DNDEBUG.
// g++ -pthread -O2 -std=c++20 -Icomponents/dmc -Icomponents/dmc/compat tests/digivice_pacing.cpp components/dmc/digivice.cpp components/dmc/isa/unsp_amalgam.cpp -o /tmp/dvpace
// /tmp/dvpace game.bin checkpoint.dv.sav 600 smooth 10:1 60:16
// "-" starts at reset. Add "walk" to supply a synthetic motion batch every ten frames.
// Keys are decimal masks from digivice.h. Each edge lasts one worker turn.
#include "digivice_smooth.h"
#include "../main/digivice_handoff.h"
#include <atomic>
#include <algorithm>
#include <cassert>
#include "digivice_test_rom.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <thread>
#include <vector>
#include <map>
#include <memory>
using namespace std::chrono;
using Time=long long;
static Time now_us() {
    return duration_cast<microseconds>(steady_clock::now().time_since_epoch()).count();
}
static uint32_t sound=0;
static void emit(int16_t v) { sound=sound*33+uint16_t(v); }
static DvTween poses[2]{};
#ifdef TEST_PANEL
extern "C" void present(const uint16_t *img,const DvBounds *bounds,DvTween *pose,int first);
#endif
// The host sink completes synchronously. Record when each finished
// picture leaves that sink separately from the guest's frame boundary.
namespace {
std::atomic<unsigned> wake;
unsigned mail,handed,assists,poses_ready;
std::vector<Time> finished;
Digivice *core;
DvTween *target;
int pos;
void consume() {
    if(target && target->count)++poses_ready;
#ifdef TEST_PANEL
    present(dv_display(core),dv_bounds(core),target,!pos);
#endif
    finished[pos]=now_us();
}
void compose(bool ui) {
    if(!dv_claim_mail(&mail))return;
    if(ui)++handed;else ++assists;
    dv_compose_staged(core);
    consume();
    __atomic_store_n(&mail,DV_MAIL_READY,__ATOMIC_RELEASE);
}
void join() {
    if(__atomic_load_n(&mail,__ATOMIC_ACQUIRE)==DV_MAIL_QUEUED)compose(false);
    while(__atomic_load_n(&mail,__ATOMIC_ACQUIRE)==DV_MAIL_DRAWING)
        std::this_thread::yield();
    assert(__atomic_load_n(&mail,__ATOMIC_ACQUIRE)==DV_MAIL_READY);
    __atomic_store_n(&mail,DV_MAIL_FREE,__ATOMIC_RELEASE);
}
void ui_loop() {
    for(;;) {
        wake.wait(0);
        if(wake.exchange(0)==2)return;
        compose(true);
    }
}
void shutdown_ui(std::thread &ui) {
    dv_join_video(core);
    wake.store(2);wake.notify_one();ui.join();
}
}

int main(int argc,char **argv) {
    if(argc<5) {
        fprintf(stderr,"Usage: %s rom checkpoint|- frames native|smooth [walk] [frame:mask ...]\n",argv[0]);
        return 2;
    }
    const char *why=nullptr;
    Digivice *d=dv_open(argv[1],test_fingerprint(argv[1]),&why);
    if(!d) {fprintf(stderr,"%s\n",why?why:"open failed");return 1;}
    std::unique_ptr<Digivice,decltype(&dv_close)> hold(d,dv_close);
    dv_square(d,true);
    if(strcmp(argv[2],"-") && !dv_load(d,argv[2])) {return 1;}
    const int frames=atoi(argv[3]);
    const bool smooth=!strcmp(argv[4],"smooth");
    if(frames<22 || (!smooth && strcmp(argv[4],"native")))return 2;
    std::map<int,unsigned> keys;
    bool walk=false;
    for(int i=5;i<argc;i++) {
        int f;unsigned k;
        if(!strcmp(argv[i],"walk"))walk=true;
        else if(sscanf(argv[i],"%d:%u",&f,&k)==2 && f>=0 && f<frames)keys[f]=k;
        else return 2;
    }
    std::vector<Time> times,gaps,work;
    unsigned fraction=0,streak=0,longest=0,splits=0;
    Time sum=0,worst=0,oversleep=0,peak_sleep=0;
    unsigned late_with_sleep=0;
    auto put=keys.begin();
    times.reserve(frames);gaps.reserve(frames);work.reserve(frames);
    core=d;
    finished.resize(frames);
    std::thread ui(ui_loop);
    Time origin=now_us(),last=origin,relax=origin+18000;
    while(int(times.size())<frames) {
        Time now=now_us();
        if(now-last>250000)last=now-250000;
        unsigned due=unsigned(now-last);
        auto dt=dv_work_us(d,due);
        last+=dt;
        bool catchup=due-dt>=250;
        if(catchup)++splits;
        int f=int(times.size());
        unsigned input=0;
        if(put!=keys.end() && put->first==f) {input=put->second;++put;}
        DvTween *out=smooth && !catchup && due<16000?&poses[f&1]:nullptr;
        int result=dv_work_split(d,dt,input,out,join);
        if(result==DV_STAGED || result==DV_FRAME) {
            target=out;pos=f;
            if(result==DV_STAGED) {
                __atomic_store_n(&mail,DV_MAIL_QUEUED,__ATOMIC_RELEASE);
                wake.store(1);wake.notify_one();
                result=DV_FRAME;
            } else consume();
        }
        if(result==DV_OFF || result==DV_ERROR || now-origin>Time(frames)*200000) {
            shutdown_ui(ui);
            fprintf(stderr,"Stopped at frame %d, status %d\n",f,result);return 1;
        }
        fraction+=dt*32;
        if(fraction>=1000){dv_audio(d,fraction/1000,emit);fraction%=1000;}
        if(result==DV_FRAME) {
            if(walk && !((f+1)%10)) {
                int16_t xyz[DV_FIFO][3]={};
                for(int j=0;j<DV_FIFO;j++){
                    double t=j*6.283185307179586/double(DV_FIFO);
                    xyz[j][1]=int(3000*std::sin(t+1));
                    xyz[j][2]=8192+int(4000*std::sin(t));
                }
                dv_motion_live(d,xyz);
            }
            auto t=now_us();
            times.push_back(t);
            if(f) {
                auto gap=t-times[f-1];gaps.push_back(gap);
                streak=gap>55000?streak+1:0;
                longest=std::max(longest,streak);
                if(gap>55000 && oversleep>=5000)++late_with_sleep;
            }
            if(f>=20)worst=std::max(worst,t-times[f-20]);
            work.push_back(sum+t-now);sum=0;oversleep=0;
        } else sum+=now_us()-now;
        // Model one tick on WAIT and a periodic yield for the worker.
        // Never inject a video deadline, adjust the ROM clock, or skip frames.
        bool sleep_wait=result==DV_WAIT && (!catchup || !dt);
        if(sleep_wait && dt && now<relax) {
            auto left=dv_wait_us(d);
            if(left && now_us()-last>=left)sleep_wait=false;
        }
        if(sleep_wait || now>=relax) {
            Time t=now_us();
            Time delay=1000-(t-origin)%1000;
            std::this_thread::sleep_for(microseconds(delay));
            oversleep=std::max(oversleep,now_us()-t-delay);
            peak_sleep=std::max(peak_sleep,oversleep);
            relax=now+18000;
        }
    }
    shutdown_ui(ui);
    Time max_gap=0;
    unsigned above55=0;
    for(int i=1;i<frames;i++) {
        Time diff=finished[i]-finished[i-1];
        assert(diff>=0);
        if(diff>55000)++above55;
        max_gap=std::max(max_gap,diff);
    }
    printf("UI %u assists %u sync %u completed_fps=%.5f completed_max=%lld completed_late=%u ",
           handed,assists,frames-handed-assists,(frames-1)*1000000./(finished.back()-finished.front()),max_gap,above55);
    std::sort(gaps.begin(),gaps.end());
    std::sort(work.begin(),work.end());
    auto total=times.back()-times.front();
    auto budget=std::upper_bound(work.begin(),work.end(),50000)-work.begin();
    auto late=gaps.end()-std::upper_bound(gaps.begin(),gaps.end(),55000);
    auto within=std::upper_bound(gaps.begin(),gaps.end(),50000)-gaps.begin();
    auto stats=dv_stats(d);
    printf("%s %s n=%d duration=%lld fps=%.5f p95=%lld max=%lld late=%td streak=%u worst20=%lld work95=%lld workMax=%lld budget=%td poses=%u splits=%u within50=%td stream_gaps=%u/%u peak_oversleep=%lld late_with_sleep=%u audio=%08x\n",
        argv[2],argv[4],frames,total,(frames-1)*1000000./total,gaps[gaps.size()*95/100],
        gaps.back(),late,longest,worst,work[work.size()*95/100],work.back(),budget,poses_ready,splits,within,stats.stream_gap[0],stats.stream_gap[1],peak_sleep,late_with_sleep,sound);
}
