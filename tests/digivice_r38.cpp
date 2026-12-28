// SPDX-License-Identifier: GPL-3.0-or-later
// g++ -std=c++20 -O2 -Wno-subobject-linkage -Icomponents/dmc -Icomponents/dmc/compat tests/digivice_r38.cpp components/dmc/isa/unsp_amalgam.cpp -o /tmp/dvr38
// /tmp/dvr38 path/to/*.bin
#include "digivice.cpp"
#include <cassert>
#include <random>

static void spans(Digivice *d) {
    auto &s=*d->cpu.m_core;
    const auto &op=d->draw;
    assert(op.rotate && op.fade && op.particles);
    static H initial[RAM],final[RAM];
    std::mt19937 rng(38);
    auto r=s.m_r;
    // Every shortcut must agree with the normal decoder including
    // stack scratch, flags, shift buffer and the exact last instruction.
    const U spans[]={op.rotate,op.fade,op.particles};
    const U limits[]={140,68,92};
    for(unsigned which=0;which<sizeof(spans)/sizeof(*spans);which++) {
        U ip=spans[which],limit=limits[which];
        assert(ip>=BOOT && op.has_bp(ip));
        for(unsigned z=0;z<500;z++) {
            U frame=0x2600;
            H *mem=d->ram,*bp=mem+frame;
            for(unsigned j=0;j<6;j++)r[j]=H(rng());
            r[6]=(rng()&0xffc0)|(ip>>16);r[7]=H(ip);
            r[5]=frame;r[0]=frame-1;
            s.m_sb=rng()&15;
            for(int j=-8;j<128;j++)bp[j]=H(rng());
            const H *p=reinterpret_cast<const H *>(d->boot)+ip-BOOT;
            unsigned expected=limit;
            bp[8]=bp[0]=0x400;bp[9]=bp[1]=0;
            if(ip==op.fade) {
                bp[10]=1+rng()%31;bp[32]=rng()%33;
                limit=68*(1+rng()%40)+rng()%68;
                expected=68*std::min<unsigned>(limit/68,bp[10]);
            }
            for(int i=0;i<40;i++)mem[0x400+i]=H(rng());
            auto start=s;
            memcpy(initial,mem,sizeof initial);
            unsigned n=d->native_bp(ip,r[6]^(z&63),p[0],limit);
            assert(n==expected && n<=limit);
            auto fast=s;
            U pc=d->pc,refpc=ip;
            memcpy(final,mem,sizeof final);
            s=start;memcpy(mem,initial,sizeof initial);
            while(n--) {
                refpc=d->cpu.pc();
                H instr=d->word(refpc);
                d->cpu.add_lpc(1);s.m_icount=100;
                d->cpu.execute_one(instr);
            }
            if(pc!=refpc || memcmp(&s,&fast,sizeof s) || memcmp(mem,final,sizeof final)) {
                printf("span %x test %d at %x / %x\n",ip,z,pc,refpc);
                for(auto q:{start,fast,s}) {for(int j=0;j<8;j++)printf("%04x ",q.m_r[j]);printf("sb %x cost %d\n",q.m_sb,q.m_icount);}
                for(U i=0;i<RAM;i++)if(mem[i]!=final[i])printf("[%x] %04x/%04x ",i,final[i],mem[i]);
                puts("");abort();
            }
        }
    }
}

// Repeated letters stay put across a slot insertion. Two copies moving
// together must never trade places in an intermediate picture.
static void lettering(Digivice *d) {
    auto &now=d->canvas->lists[d->active_list];
    auto &old=d->canvas->lists[d->active_list^1];
    std::fill_n(now,128,Digivice::Object{});
    std::fill_n(old,128,Digivice::Object{});
    for(int i=0;i<2;++i) {
        old[i]={128,int16_t(58+9*i),98,0xa50,16,16,16,16,64,32,0};
        now[i+1]=old[i];
    }
    for(int distance:{0,-2}) {
        int8_t dx[128]={},dy[128]={};
        unsigned appeared=0;
        for(int i=0;i<2;++i)now[i+1].x=old[i].x+distance;
        d->motion_vectors(dx,dy,appeared);
        assert(!appeared && dx[1]==distance && dx[2]==distance);
    }
}

static void seams(Digivice *d) {
    using Cell=Digivice::Object;
    Cell line[]={{128,44,-23,0x44f1,40,40,64,64,58,20,0},
                 {2176,44,14,0x44f1,40,40,64,64,58,20,0}};
    line[1].opacity=8;
    assert(Digivice::join_cells(line,2)==1);
    line[1].opacity=58;
    assert(Digivice::join_cells(line,2)==2 && line[0].y+line[0].dh==line[1].y);
    Cell grid[16];
    constexpr int pos[]={-13,25,62,100};
    for(unsigned i=0;i<16;i++)
        grid[i]={128+3072*i,int16_t(pos[i%4]),int16_t(pos[i/4]),0xf2,40,40,64,64,64,20,0};
    assert(Digivice::join_cells(grid,16)==16);
    for(int i=0;i<16;i++) {
        if(i%4)assert(grid[i-1].x+grid[i-1].dw==grid[i].x);
        if(i>=4)assert(grid[i-4].y+grid[i-4].dh==grid[i].y);
    }
    for(int flip:{4,8,12}) {
        for(int i=0;i<4;i++) {
            int pos=i^(flip>>2);
            grid[i]={U(128+2048*i),int16_t(37*(pos%2)),int16_t(37*(pos/2)),
                     H(0x1f1|flip),40,40,64,64,64,20,0};
        }
        assert(Digivice::join_cells(grid,4)==4);
        Cell &first=grid[flip>>2];
        assert(first.x+first.dw==grid[(flip>>2)^1].x);
        assert(first.y+first.dh==grid[(flip>>2)^2].y);
    }
    // A translucent rotated quad with a single constant texel colour.
    // The inner disk must have exactly one blend at every angle.
    static B original[8192];
    memcpy(original,d->boot+0x40000,sizeof original);
    memset(d->boot+0x40000,0x11,sizeof original);
    d->reg(0x7301)=0x7fff;
    for(int a=1;a<64;a++) {
        int c=Digivice::sine(a+16),s=Digivice::sine(a);
        for(int i=0;i<4;i++) {
            int x=i&1?1:-1,y=i&2?1:-1;
            int cx=64+int(std::round(30.5*(x*c-y*s)/16384.0));
            int cy=64+int(std::round(30.5*(x*s+y*c)/16384.0));
            H *reg=&d->reg(0x7400+4*i);
            reg[0]=(0x40000+BOOT*2+2048*i)/16;
            reg[1]=((cx-64)&1023)|(a<<10);
            reg[2]=((127-cy)&1023)|(32<<10);
            reg[3]=0x40f1;d->reg(0x7600+i)=32<<8;
        }
        d->render();
        auto &objects=d->canvas->lists[d->active_list];
        assert(objects[0].pitch);
        H expected=Digivice::blend_pixel(0,65535,32);
        for(int y=0;y<128;y++)for(int x=0;x<128;x++) {
            H pixel=d->pixels[y*128+x];
            int dx=2*x-127,dy=2*y-127;
            assert(pixel==expected || (!pixel && dx*dx+dy*dy>118*118));
        }
    }
    memcpy(d->boot+0x40000,original,sizeof original);
}

static void play(const char *path,U id,bool walk) {
    const char *why=nullptr;
    Digivice *d=dv_open(path,id,&why),*ref=dv_open(path,id,&why);
    assert(d && ref);
    dv_square(d,true);dv_square(ref,true);
    // A full native redraw without the decoded tile cache is independent
    // of clipping, texture reuse and both alternating Smooth snapshots.
    free(ref->tiles);ref->tiles=nullptr;
    const char *keys=walk?"aaa":d->model==DV_ARK?"aaa....r..r.r.r.r.r.r.r.a....a....r.r.r.r.a":
                     d->model==DV_25?"r.a.a.a.......a......r.r.r.r.a....a....r.r.a":
                     "aaa....r..r.r.r.r.r.r.a....a....r.r.r.r.r.a";
    const unsigned end=walk?(d->model==DV_ARK?1400:850):d->model==DV_ARK?1250:950;
    auto buffers=new DvTween[2]{};
    unsigned index=0,frames=0,moves=0,irqs=0,splits=0;
    unsigned host=0,charged=0,dt=250,seed=1311,frac=0;
    for(unsigned n=0;frames<end;n++) {
        assert(n<750000);
        unsigned idx=(frames-100)/10;
        char ch=frames>=100 && frames%10<2 && idx<strlen(keys)?keys[idx]:0;
        unsigned keys_now=ch=='a'?DV_OK:ch=='r'?DV_NEXT:0;
        host+=dt;
        unsigned available=host-charged;
        unsigned slice=dv_slice_us(d,available);
        assert(slice<=available && slice<=80000);
        charged+=slice;
        bool late=host-charged>=250;
        splits+=late;
        U reads=d->reads;
        DvTween *out=buffers+index;
        int r=dv_run_video(d,slice,keys_now,4096,out);
        ref->repaint=true;
        assert(r<DV_OFF && r==dv_run(ref,slice,keys_now,4096));
        frac+=32*slice;
        assert(dv_audio(d,frac/1000,nullptr)==dv_audio(ref,frac/1000,nullptr));
        frac%=1000;
        seed=seed*1664525+1013904223;
        dt=r==DV_WAIT && (!late || !slice)?850+seed%250:110+seed%130;
        dt+=1700*(d->reads-reads);
        if(r!=DV_FRAME)continue;
        dt+=1200+(seed>>16)%1700;
        if(frames==390 || frames==798 || frames==835)dt+=36000;
        ++frames;
        assert(!memcmp(d->pixels,ref->pixels,DV_SIDE*DV_SIDE*sizeof(H)));
        assert(!memcmp(d->ram,ref->ram,RAM*sizeof(H)));
        assert(!memcmp(d->state,ref->state,sizeof(Registers)));
        if(out->count) {
            assert(!memcmp(out->end,d->pixels,sizeof out->end));
            for(unsigned k=0;k<out->count;k++) {
                auto &p=out->parts[k];
                assert(p.start+p.w*p.h<=DV_TEXELS);
            }
            ++moves;index^=1;
        }
        if(walk && frames>=210 && frames%10==0) {
            int16_t xyz[DV_FIFO][3]={};
            for(int j=0;j<DV_FIFO;j++) {
                double t=j*6.283185307179586/double(DV_FIFO);
                xyz[j][1]=int(3000*std::sin(t+1));
                xyz[j][2]=8192+int(4000*std::sin(t));
            }
            bool sent=dv_motion_live(d,xyz);
            assert(sent==dv_motion_live(ref,xyz));
            irqs+=sent;
        }
    }
    const auto stats=dv_stats(d);
    assert(host-charged<250000);
    if(!walk || stats.music)assert(stats.music && splits);
    assert(!stats.stream_gap[0] && !stats.stream_gap[1]);
    if(walk) {
        const U addr=d->model==DV_25?0x15a1:d->model==DV_D3?0x1349:0x135b;
        assert(irqs>(end-210)/10-8 && d->ram[addr]>0);
    }
    printf("%s %s %u frames, %u tweens, %u sensor batches, %u timed slices, DAC gaps %u/%u\n",
           dv_title(d->model,d->edition),walk?"walk":"scene",frames,moves,irqs,splits,
           stats.stream_gap[0],stats.stream_gap[1]);
    dv_close(d);dv_close(ref);delete[] buffers;
}
int main(int argc,char **argv) {
    assert(argc>1);
    for(int i=1;i<argc;i++) {
        static B header[65536];
        FILE *f=fopen(argv[i],"rb");
        assert(f && fread(header,1,sizeof header,f)==sizeof header);fclose(f);
        U id=fnv(header,sizeof header);
        const char *why=nullptr;
        auto d=dv_open(argv[i],id,&why);assert(d);
        lettering(d);seams(d);spans(d);dv_close(d);
        play(argv[i],id,false);
        play(argv[i],id,true);
    }
}
