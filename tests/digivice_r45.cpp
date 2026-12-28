// SPDX-License-Identifier: GPL-3.0-or-later
// Compile as for digivice_r44.cpp. Supply your own unlocked D-Ark Red.
// The single-step oracle and randomized local variables test the fast
// paths independently of the battle. No ROM bytes or saved games included.
#include "digivice.cpp"
#include <cassert>
#include <random>
#include <unistd.h>

static const char *rom;
static Digivice *open_red() {
    const char *why;
    auto d=dv_open(rom,ARK,&why);
    assert(d && d->edition==0x25139b43);
    dv_square(d,true);return d;
}
static void instructions() {
    auto d=open_red(),ref=open_red();
    assert(d->draw.imu && d->draw.norm64 && d->draw.shl64 && d->draw.high && d->draw.low);
    auto &a=*d->cpu.m_core,&b=*ref->cpu.m_core;
    std::mt19937 random(458);
    for(unsigned i=0;i<24000;i++) {
        U cases[]={0x5dcb7,0x5dd1f,0x6103b,0x60eeb,0x1e5a4,0x1e5fd};
        U ip=cases[i%6],sp=0x2100;
        H *p=d->ram+sp;
        for(int j=-8;j<=48;j++)p[j]=random();
        for(int j=0;j<48;j++)d->ram[0x200+j]=random();
        p[1]=0x1041;p[2]=0x5678;
        for(int j=1;j<6;j++)a.m_r[j]=H(random());
        a.m_r[0]=sp;a.m_r[6]=(random()&0xffc0)|(ip>>16);a.m_r[7]=H(ip);
        a.m_sb=random()&15;
        d->reg(0x78c0)=random()&255;
        d->imu_addr=i&1?0x27:0x28;
        d->motion_byte=0;d->motion=d->live;
        ref->motion=ref->live;
        for(unsigned k=0;k<3;k++)d->live[0][k]=ref->live[0][k]=int16_t(random());
        ref->imu_addr=d->imu_addr;ref->motion_byte=0;
        ref->single=d->single=i&1;
        if(i%6<2) {
            p[3]=0x30;p[4]=1+random()%6;p[5]=i&1?sp+10:0x200;p[6]=0;
            if(i%11==0)d->ram[p[5]]=0x22;
        } else if(i%6<4) {
            auto v=((uint64_t(random())<<32)|random())>>(random()%64);
            memcpy(p+3,&v,8);
        } else {
            p[3]=random()%12;p[21]=0x200;p[22]=0;
            a.m_r[5]=sp+1;
        }
        b=a;
        memcpy(ref->ram,d->ram,2*RAM);
        memcpy(ref->state->regs,d->state->regs,sizeof d->state->regs);
        U n=0;
        do {
            H op=ref->word(ref->cpu.pc());
            ref->cpu.add_lpc(1);b.m_icount=100;ref->cpu.execute_one(op);
            ++n;
            assert(n<=500);
        } while(ref->cpu.pc()!=(i%6<4?0x15678:ip));
        if(i%6==2) {
            auto copy=a;H scope[7];memcpy(scope,p,sizeof scope);
            assert(Digivice::normalise64(copy.m_r,scope)==n);
            assert(!memcmp(scope,ref->ram+sp,sizeof scope));
            assert(!memcmp(copy.m_r+1,b.m_r+1,4*sizeof(U)));
        }
        if(i%6==3) {
            auto copy=a;H scope[9];memcpy(scope,p-1,sizeof scope);
            assert(Digivice::logical_shift64(copy.m_r,scope+1,copy.m_sb)==n);
            assert(!memcmp(scope,ref->ram+sp-1,sizeof scope));
            assert(!memcmp(copy.m_r+1,b.m_r+1,4*sizeof(U)) && copy.m_sb==b.m_sb);
        }
        U left=d->local_run(n);
        // A short slice may end inside the shift's ordinary MMIO/ISA fallback.
        assert(!left || i%6==3);
        for(U j=0;j<left;j++) {
            H op=d->word(d->cpu.pc());
            d->cpu.add_lpc(1);a.m_icount=100;d->cpu.execute_one(op);
        }
        assert(!memcmp(&a,&b,sizeof a));
        assert(!memcmp(ref->ram,d->ram,2*RAM));
        assert(!memcmp(ref->state->regs,d->state->regs,sizeof d->state->regs));
        assert(d->imu_phase==ref->imu_phase && d->imu_addr==ref->imu_addr &&
               d->data_ready==ref->data_ready && d->motion_byte==ref->motion_byte);
    }
    puts("24,000 fast spans matched single stepping");
    dv_close(d);dv_close(ref);
}

// Stop at arbitrary cycle budgets and compare both restoring divides
// with the same guest looping one instruction at a time.
static void divisions() {
    auto d=open_red(),ref=open_red();
    auto &a=*d->cpu.m_core,&b=*ref->cpu.m_core;
    std::mt19937 rng(845);
    for(unsigned i=0;i<12000;i++) {
        bool wide=i&1;
        U ip=wide?d->hw.div64:d->hw.divide;
        if(i&2)ip-=wide?0x17e:41;
        auto p=d->ram+0x2200;
        for(int j=0;j<20;j++)p[j]=rng();
        p[wide?15:11]=rng()%(wide?64:32);
        if(wide && (i&4)) {
            for(unsigned j=0;j<=i%4;j++)p[10-j]=p[14-j];
        }
        for(int j=1;j<=4;j++)a.m_r[j]=H(rng());
        a.m_r[0]=0x21ff;a.m_r[5]=0x2200;
        a.m_r[6]=(rng()&0xffc0)|(ip>>16);a.m_r[7]=H(ip);a.m_sb=rng()&15;
        b=a;memcpy(ref->ram+0x2200,p,40);
        unsigned limit=63+rng()%3000;
        unsigned slots=wide?Digivice::divide64(a.m_r,p,a.m_r[6],a.m_sb,limit):
                            Digivice::divide_loop(a.m_r,p,a.m_r[6],a.m_sb,limit,false);
        assert(slots<=limit);
        for(unsigned j=0;j<slots;j++) {
            auto op=ref->word(ref->cpu.pc());
            ref->cpu.add_lpc(1);b.m_icount=100;ref->cpu.execute_one(op);
        }
        assert(ref->cpu.pc()==ip+((a.m_r[4]&0x8000)?wide?79u:27u:0u));
        assert(!memcmp(p,ref->ram+0x2200,40));
        assert(!memcmp(a.m_r,b.m_r,7*sizeof(U)) && a.m_sb==b.m_sb);
    }
    dv_close(d);dv_close(ref);
    puts("12,000 division slices matched single stepping");
}

// Reach AREA 3 from boot using the same input path as the other Red
// tests. Start each comparison at the same checkpoint. Never set a
// battle result, counter, or slot in the cartridge's memory.
struct Driver {
    unsigned due=0;
    int64_t now=0,next=0,panel=0;
    unsigned sent=0,consumed=0,windows=0;
    bool incoming=false,active=false;
    void frame(Digivice *d,unsigned key,unsigned rate=0,unsigned axis=0,
               bool busy=false,DvTween *tween=nullptr) {
        for(unsigned i=0;i<500;i++) {
            if(!due)due=1000;
            unsigned dt=dv_slice_us(d,due);
            if(!dt){due+=1000;continue;}
            due-=dt;
            if(active!=dv_shake_active(d)) {
                active=!active;
                if(active){++windows;next=now+(busy?60000:0);}
            }
            if(active && now>=next && now>=panel) {
                int16_t xyz[3]={0,0,8192};
                double angle=now*6.283185307179586*rate/1000000.0;
                xyz[axis]+=int(12000*std::sin(angle));
                if(dv_shake_sample(d,xyz)) {
                    assert(!dv_shake_sample(d,xyz));
                    incoming=true;sent++;
                    next=now+10000;
                }
            }
            auto status=dv_run_video(d,dt,key,4096,tween);
            key=0;now+=dt;
            assert(status<DV_OFF);
            dv_audio(d,dt*32/1000,nullptr);
            if(incoming && !dv_shake_pending(d)) {
                assert(d->motion_byte==6);
                ++consumed;incoming=false;
            }
            if(status==DV_FRAME) {
                if(busy)panel=now+26000;
                return;
            }
        }
        assert(false);
    }
};
static void encounter(const char *path) {
    auto d=open_red();
    Driver run;
    for(unsigned f=0;f<165;f++)run.frame(d,(f==100 || f==110 || f==120)?DV_OK:0);
    assert(dv_save(d,path));dv_close(d);
    d=open_red();assert(dv_load(d,path));run={};
    int16_t xyz[DV_FIFO][3]={};
    for(int j=0;j<DV_FIFO;j++) {
        double t=j*6.283185307179586/double(DV_FIFO);
        xyz[j][1]=int(3000*std::sin(t+1));
        xyz[j][2]=8192+int(4000*std::sin(t));
    }
    for(unsigned f=0;f<4200;f++) {
        unsigned key=0;
        for(unsigned n:{5,30,50,110,190,210})if(f==n)key=DV_NEXT;
        for(unsigned n:{75,150,290,330,365})if(f==n)key=DV_OK;
        for(unsigned n:{2290,3135,3750,3960})if(f==n)key=DV_BACK;
        run.frame(d,key);
        if(f+1>=370 && (f+1)%10==0)dv_motion_live(d,xyz);
    }
    assert(!dv_shake_active(d) && dv_save(d,path));dv_close(d);
}
static bool clear_message(Digivice *d) {
    bool l=false,r=false;
    for(auto &p:d->canvas->lists[d->active_list])if(p.w && p.y==93) {
        l|=p.address==0x2fc270;r|=p.address==0x2fc470;
    }
    return l && r;
}
static DvTween tween;
static void battle(const char *path,unsigned hz,unsigned axis,bool busy,bool reload=false) {
    auto d=open_red();assert(dv_load(d,path));
    memset(tween.tiles,0,sizeof tween.tiles);
    bool clear=false,restored=false;
    Driver run;
    for(unsigned f=0;f<2400u;f++) {
        run.frame(d,(f>=50 && f<=450 && (f-50)%80==0)?DV_OK:0,hz,axis,busy,busy?&tween:nullptr);
        if(reload && f==615) {
            char tmp[]="/tmp/ark45-mid-XXXXXX";
            int fd=mkstemp(tmp);assert(fd>=0);close(fd);
            assert(dv_shake_active(d) && !dv_shake_pending(d) && dv_save(d,tmp));
            dv_close(d);d=open_red();assert(dv_load(d,tmp) && dv_shake_active(d));
            assert(!unlink(tmp));restored=true;
        }
        clear|=clear_message(d);
    }
    printf("%u Hz axis %u, simulated panel %u ms, %u windows, %u/%u reads, CLEAR %u\n",
           hz,axis,busy?26:0,run.windows,run.consumed,run.sent,unsigned(clear));
    assert(clear==bool(hz) && run.windows && reload==restored);
    assert(run.sent==run.consumed && run.consumed>=75 && !dv_shake_active(d));
    dv_close(d);
}
int main(int argc,char **argv) {
    assert(argc==2);rom=argv[1];instructions();divisions();
    char path[]="/tmp/ark45-XXXXXX";
    int fd=mkstemp(path);assert(fd>=0);close(fd);
    encounter(path);
    battle(path,0,0,false);
    for(unsigned axis=0;axis<3;axis++)battle(path,4,axis,false);
    battle(path,5,0,true);
    battle(path,7,1,true,true);
    assert(!unlink(path));
}
