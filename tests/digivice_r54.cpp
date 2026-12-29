// SPDX-License-Identifier: GPL-3.0-or-later
// g++ -std=c++20 -O2 -Wno-subobject-linkage -Icomponents/dmc -Icomponents/dmc/compat tests/digivice_r54.cpp components/dmc/isa/unsp_amalgam.cpp -o /tmp/dvr54
// /tmp/dvr54 one-or-more-original-cartridges.bin
#include "digivice.cpp"
#include "digivice_test_rom.h"
#include <cassert>
#include <random>

static void spans(Digivice *d,Digivice *ref) {
    auto &a=*d->cpu.m_core,&b=*ref->cpu.m_core;
    const auto &op=d->draw;
    std::mt19937 rng(54);
    unsigned ok=0,slow=0,sites=0;
    for(U ip:{op.ark_map,op.ark_xy,op.ark_pose,op.ark_desc,op.copy12[0],
              op.copy12[1],op.ark_obj,op.bank[0],op.bank[1],op.bank[2],
              op.palette_row,op.high,op.low,op.magnitude,op.append,op.factors,
              op.indices[1],op.init_flags,op.dimensions,op.norm64,op.shl64}) {
        if(!ip)continue;
        bool entry=ip==op.shl64 || ip==op.norm64;
        assert(entry?op.special_entry(ip):op.has_bp(ip));
        ++sites;
        unsigned hits=0;
        for(unsigned t=0;t<4096;++t) {
            constexpr U bp=0x2100;
            auto mem=d->ram,p=mem+bp;
            for(int j=-32;j<128;++j)p[j]=H(rng());
            for(int j=0x180;j<0x220;++j)mem[j]=H(rng());
            auto r=a.m_r;
            for(int i=1;i<=4;++i)r[i]=H(rng());
            r[0]=bp-1;r[5]=bp;
            r[6]=(rng()&0xffc0)|(ip>>16);r[7]=H(ip);
            a.m_sb=rng()&15;
            unsigned budget=rng()%530;
            if(ip==op.ark_obj) {
                p[38]=t%13?bp+50:bp;p[39]=0;
                d->put_pair(p,BOOT+rng()%0x60000);
            } else if(ip==op.bank[0] || ip==op.bank[1] || ip==op.bank[2]) {
                U small=d->model==DV_25;
                U src=ip==op.bank[0]?3:ip==op.bank[1]?6-small:64;
                p[src]=1+rng()%0x1fff;p[src+1]=0;
                p[ip==op.bank[0]?9-small:ip==op.bank[1]?25-2*small:0]=t%3;
            } else if(ip==op.palette_row) {
                p[1]=0x180;p[2]=0;p[3]=rng()%18;p[4]=0x181;p[5]=0;
            } else if(ip==op.high || ip==op.low) {
                p[2]=rng()%14;p[20]=0x180;p[21]=0;
            } else if(ip==op.magnitude) {
                r[0]=bp-3;
            } else if(ip==op.append || ip==op.factors) {
                d->put_pair(p+(d->model==DV_25?29:33),0x180);
                mem[0x206]=0x260;mem[0x207]=0;mem[0x208]=0x300;mem[0x209]=0;
                mem[0x26f]=rng()%20;mem[0x272]=0x400;mem[0x273]=0;mem[0x375]=H(rng());
            } else if(ip==op.indices[1]) {
                d->put_pair(p+7,t%2?0x153000+rng()%4096:0xc000+rng()%5000);
            } else if(ip==op.init_flags) {
                p[7]=0x180;p[8]=0;
            } else if(ip==op.dimensions) {
                p[51]=0x180;p[52]=0;
                d->put_pair(mem+0x180,t%2?0x280:0x10000+rng()%0x20000);
            } else if(entry) {
                H *sp=p-1;
                if(ip==op.norm64)for(unsigned j=0;j<t%5;j++)sp[6-j]=0;
            } else {
                auto src=p+(ip==op.ark_desc?8:ip==op.ark_map?52:0);
                auto dst=src+(ip==op.ark_desc?3:2);
                d->put_pair(src,t%3==0?0x6ff00:t%3==1?0x180:bp+88);
                dst[0]=0x180+rng()%4;dst[1]=0;
                dst[2]=rng()%4;dst[3]=0;dst[4]=1+rng()%12;dst[5]=0;
                if(t%13==0)dst[0]=U(src-mem);
            }
            d->pc=ref->pc=ip;
            b=a;memcpy(ref->ram,mem,2*RAM);
            unsigned n=0;
            if(entry && budget>=37) {
                auto sp=mem+r[0];
                bool shift=ip==op.shl64;
                n=shift?d->logical_shift64(r,sp,a.m_sb):d->normalise64(r,sp);
                d->pc=ip+(shift?56:37);r[6]=sp[1];r[7]=sp[2];r[0]+=2;a.m_icount=92;
            } else if(!entry)n=d->native_bp(ip,r[6],d->word(ip),budget);
            assert(n<=budget);
            for(unsigned j=0;j<n;j++) {
                ref->pc=ref->cpu.pc();
                H word=ref->word(ref->pc);
                ref->cpu.add_lpc(1);b.m_icount=100;ref->cpu.execute_one(word);
            }
            if(d->pc!=ref->pc || memcmp(&a,&b,sizeof a) || memcmp(mem,ref->ram,2*RAM)) {
                fprintf(stderr,"span %05x trial %u used %u/%u\n",ip,t,n,budget);
                abort();
            }
            if(n)++hits;
        }
        assert(hits && hits<4096);
        ok+=hits;slow+=4096-hits;
    }
    printf("%s %u sites %u matched %u unchanged fallbacks\n",dv_title(d->model,d->edition),sites,ok,slow);
}

static int16_t samples[2][1400];
static unsigned seen[2];
static void left(int16_t sample) {assert(seen[0]<1400);samples[0][seen[0]++]=sample;}
static void right(int16_t sample) {assert(seen[1]<1400);samples[1][seen[1]++]=sample;}

static void deadline(Digivice *d,Digivice *ref) {
    assert(d->mix_tail && ref->mix_tail);
    for(unsigned mask=1;mask<=3;mask++)for(unsigned delay=1;delay<=640;++delay) {
        seen[0]=seen[1]=0;
        const unsigned saved=d->recovered;
        unsigned expected=0;
        for(auto dev:{d,ref}) {
            dev->reset();
            for(unsigned i=0;i<2;i++) {
                dev->reg(0x78f0+8*i)=0x4000;
                auto &v=dev->dac[i];
                for(unsigned j=0;j<640;j++)v.samples[j]=H(j*1777-10000+i*311);
                unsigned prefix=i==0?delay%29:0;
                v.tail=640-prefix;
                v.request=dev==d && (mask&(1u<<i));
                v.head=v.request?640:1280;
                if(v.request)expected+=delay-prefix;
            }
        }
        // Split the wait at uneven block boundaries. Voice and music
        // can run out at different positions in the same block.
        for(unsigned n=0;n<delay;) {
            unsigned step=std::min(39u,delay-n);
            dv_audio(d,step,left);dv_audio(ref,step,right);
            n+=step;
        }
        for(auto &v:d->dac){v.head=1280;v.request=false;}
        dv_audio(d,640-delay,left);dv_audio(ref,640-delay,right);
        assert(!d->held_mix && !d->stream_gap[0] && !d->stream_gap[1]);
        assert(d->recovered==saved+expected);
        assert(seen[0]==640 && seen[1]==640 && !memcmp(samples[0],samples[1],640*sizeof(int16_t)));
    }
    // A permanently blocked transfer cannot stall the other channel.
    d->reset();seen[0]=0;
    d->reg(0x78f8)=0x4000;
    auto &v=d->dac[1];v.tail=v.head=640;v.request=true;
    dv_audio(d,640,left);
    assert(!seen[0] && d->held_mix==640);
    dv_audio(d,8,left);
    assert(seen[0]==640 && d->stream_gap[1]==640 && d->held_mix==8);
    d->write16(0x78f8,0);
    dv_audio(d,8,left);
    assert(!d->held_mix && seen[0]==648 && d->stream_gap[1]==648);
    // Optional PSRAM unavailable. Keep reporting the true shortage.
    auto scratch=d->mix_tail;d->mix_tail=nullptr;
    d->reset();d->reg(0x78f8)=0x4000;
    v.tail=v.head=640;v.request=true;
    dv_audio(d,520,left);
    assert(!d->held_mix && seen[0]==1168 && d->stream_gap[1]==1168);
    d->mix_tail=scratch;
    puts("1920 delayed voice/music comparisons, bounded fallback and low memory passed");
}

int main(int argc,char **argv) {
    assert(argc>1);
    for(int arg=1;arg<argc;arg++) {
        const char *why=nullptr;
        U fp=test_fingerprint(argv[arg]);
        auto d=dv_open(argv[arg],fp,&why),ref=dv_open(argv[arg],fp,&why);
        assert(d && ref);
        spans(d,ref);
        deadline(d,ref);
        dv_close(d);dv_close(ref);
    }
}
