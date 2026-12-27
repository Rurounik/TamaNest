// SPDX-License-Identifier: GPL-3.0-or-later
// g++ -std=c++20 -O2 -pthread -Wno-subobject-linkage -Icomponents/dmc -Icomponents/dmc/compat tests/digivice_r53.cpp components/dmc/isa/unsp_amalgam.cpp -o /tmp/dvr53
// /tmp/dvr53 your-digivice.bin [checkpoint [frames [comma-separated-frame=key]]]
// Reproduce the two owners with the firmware's claim primitive. The second
// cartridge is synchronous. No ROM, save, platform SDK or driver is embedded.
#include "digivice.cpp"
#include "../main/digivice_handoff.h"
#include <atomic>
#include <cassert>
#include "digivice_test_rom.h"
#include <cstdlib>
#include <thread>
#include <vector>

namespace {
Digivice *device,*reference;
DvTween buffers[2][2]{};
unsigned mail,claimed,assisted,queued,checked,overlap,part;
bool tween;
std::atomic<bool> stop;
unsigned state() {return __atomic_load_n(&mail,__ATOMIC_ACQUIRE);}
void publish(unsigned s) {__atomic_store_n(&mail,s,__ATOMIC_RELEASE);}
void draw() {
    dv_compose_staged(device);
    publish(DV_MAIL_READY);
}
void compare() {
    assert(!memcmp(dv_display(device),dv_display(reference),DV_SIDE*DV_SIDE*2));
    assert(!memcmp(dv_bounds(device),dv_bounds(reference),sizeof(DvBounds)));
    assert(dv_battle_pad(device)==dv_battle_pad(reference));
    if(tween)assert(!memcmp(&buffers[0][part],&buffers[1][part],sizeof(DvTween)));
    ++checked;
}
void join() {
    if(dv_claim_mail(&mail)) {++assisted;draw();}
    while(state()==DV_MAIL_DRAWING)std::this_thread::yield();
    assert(state()==DV_MAIL_READY);
    compare();
    publish(DV_MAIL_FREE);
}
void consumer() {
    while(!stop.load()) {
        if(state()!=DV_MAIL_QUEUED || !dv_claim_mail(&mail)) {
            std::this_thread::yield();
            continue;
        }
        ++claimed;
        if(claimed%7==0)std::this_thread::yield();
        draw();
    }
}
std::vector<int16_t> pcm[2];
void left(int16_t v) {pcm[0].push_back(v);}
void right(int16_t v) {pcm[1].push_back(v);}
unsigned fenced;
void draw_before_release() {
    assert(device->job.sealed);
    dv_compose_staged(device);
    assert(!device->job.sealed);
    ++fenced;
}
// Test a 4 KiB sprite straddling two sectors and a page boundary.
// The second sector is a writable overlay. Nothing is saved to disk.
void boundaries(const char *rom) {
    const char *why=nullptr;
    auto *d=device=dv_open(rom,test_fingerprint(rom),&why);
    auto *ref=dv_open(rom,test_fingerprint(rom),&why);
    assert(d && ref);
    const U addr=PINNED+PAGE*7-16,index=(addr+BOOT*2)/16;
    for(auto *a:{d,ref}) {
        memset(&a->reg(0x7400),0,0x280*sizeof(H));
        a->reg(0x7400)=H(index);a->reg(0x7401)=0;
        a->reg(0x7402)=(32<<10)|63;a->reg(0x7403)=0xf3;
        a->reg(0x7600)=index>>16;
        for(int k=0;k<256;k++)a->reg(0x7300+k)=H(127*k);
        // A cold source remains synchronous.
        assert(!a->render(nullptr,true));
        assert(!a->io_error);
        memset(a->sector(addr+16),0x17,BLOCK);
    }
    for(int step=0;step<4;step++) {
        d->repaint=ref->repaint=true;
        assert(d->render(nullptr,true));
        d->video_join=draw_before_release;
        ref->render();
        // Change live registers after sealing, force a page miss, a
        // sector write, a radio boundary, then an explicit park.
        d->reg(0x7401)=11;d->reg(0x7300+0x17)=0;
        switch(step) {
        case 0: d->rom(PINNED+19*PAGE);break;
        case 1: *d->sector(addr+16)=*ref->sector(addr+16)=0x27;break;
        case 2: dv_radio_memory(d,true);break;
        case 3: dv_join_video(d);break;
        }
        assert(!d->video_join && fenced==unsigned(step+1));
        assert(!memcmp(dv_display(d),dv_display(ref),DV_SIDE*DV_SIDE*2));
        d->reg(0x7401)=0;d->reg(0x7300+0x17)=127*0x17;
    }
    dv_close(d);dv_close(ref);
}
void exercise(const char *rom,const char *save,int frames,const char *inputs,bool smooth) {
    const char *why=nullptr;
    device=dv_open(rom,test_fingerprint(rom),&why);reference=dv_open(rom,test_fingerprint(rom),&why);
    assert(device && reference);
    for(auto d:{device,reference}) {
        dv_square(d,true);
        if(save && strcmp(save,"-"))assert(dv_load(d,save));
    }
    std::vector<unsigned> keys(frames);
    // Use the original button path through the D-3 / 25th menu
    // when starting from power-on. Explicit keys override this script.
    if(!inputs && (!save || !strcmp(save,"-")) && device->model!=DV_ARK) {
        const char *seq=device->model==DV_D3?"aaa....r..r.r.r.r.r.r.a....a....r.r.r.r.r.a":
                                            "r.a.a.a.......a......r.r.r.r.a....a....r.r.a";
        for(size_t f=100;f<keys.size() && (f-100)/10<strlen(seq);++f) {
            char k=seq[(f-100)/10];
            if(f%10<2)keys[f]=k=='r'?DV_NEXT:k=='a'?DV_OK:0;
        }
    }
    for(const char *p=inputs;p && *p;) {
        unsigned f,k;
        assert(sscanf(p,"%u=%u",&f,&k)==2 && f<keys.size());
        keys[f]=k;p=strchr(p,',');if(p)p++;
    }
    memset(buffers,0,sizeof(buffers));
    unsigned count=0,due=0,frac=0,staged=0;
    unsigned long long samples=0;
    int fr=0;
    stop=false;
    std::thread ui(consumer);
    while(fr<frames && ++count<2000u*frames) {
        if(!due)due=device->model==DV_ARK?1000:250;
        unsigned dt=dv_work_us(device,due);
        assert(dt==dv_work_us(reference,due));
        if(!dt)due+=250;
        due-=dt;
        if(state()==DV_MAIL_DRAWING)++overlap;
        unsigned k=keys[fr];keys[fr]=0;
        unsigned next=fr&1;
        int a=dv_work_split(device,dt,k,smooth?&buffers[0][next]:nullptr,join);
        assert(a!=DV_ERROR && a!=DV_OFF);
        int b=dv_work(reference,dt,k,smooth?&buffers[1][next]:nullptr);
        assert((a==DV_STAGED?int(DV_FRAME):a)==b);
        assert(!memcmp(device->cpu.m_core,reference->cpu.m_core,sizeof(*device->cpu.m_core)));
        assert(device->pc==reference->pc && device->unspent==reference->unspent);
        if(b==DV_FRAME) {
            part=next;tween=smooth;
            assert(!memcmp(device->ram,reference->ram,RAM*2));
            assert(!memcmp(device->state->regs,reference->state->regs,sizeof(device->state->regs)));
            assert(state()==DV_MAIL_FREE);
            if(a==DV_STAGED) {
                ++queued;++staged;
                publish(DV_MAIL_QUEUED);
                // Occasionally park before the UI gets a chance to draw.
                if(fr%29==1)dv_join_video(device);
            } else compare();
            ++fr;
        }
        frac+=dt*32u;
        pcm[0].clear();pcm[1].clear();
        bool x=dv_audio(device,frac/1000,left);
        bool y=dv_audio(reference,frac/1000,right);
        assert(x==y && pcm[0]==pcm[1]);
        samples+=pcm[0].size();frac%=1000;
        if(b==DV_FRAME && fr%10==0 && device->model==DV_ARK) {
            int16_t v[DV_FIFO][3]={};
            for(int j=0;j<DV_FIFO;j++) {
                double t=j*6.283185307179586/double(DV_FIFO);
                v[j][1]=int(3000*std::sin(t+1));
                v[j][2]=8192+int(4000*std::sin(t));
            }
            bool m=dv_motion_live(device,v);assert(m==dv_motion_live(reference,v));
        }
    }
    dv_join_video(device);
    stop=true;ui.join();
    assert(fr==frames && state()==DV_MAIL_FREE);
    printf("%s frames %u queued %u PCM %llu\n",smooth?"Smooth":"Native",fr,staged,samples);
    dv_close(device);dv_close(reference);
}
}
int main(int argc,char **argv) {
    assert(argc>=2);
    boundaries(argv[1]);
    int frames=argc>3?atoi(argv[3]):320;
    assert(frames>0);
    for(bool smooth:{false,true})
        exercise(argv[1],argc>2?argv[2]:nullptr,frames,argc>4?argv[4]:nullptr,smooth);
    assert(checked==2u*frames && queued==claimed+assisted);
    printf("checked %u UI %u assists %u concurrent slices %u\n",checked,claimed,assisted,overlap);
}
