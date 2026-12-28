// SPDX-License-Identifier: GPL-3.0-or-later
// Run from the project root with your own cartridges.
// g++ -std=c++20 -O2 -Wno-subobject-linkage -Icomponents/dmc -Icomponents/dmc/compat tests/digivice_r34.cpp components/dmc/isa/unsp_amalgam.cpp -o /tmp/dvr34
// /tmp/dvr34 path/to/*.bin
#include "digivice.cpp"
#include <random>
#include <cassert>
static void spans(Digivice *d) {
    auto &s=*d->cpu.m_core;
    const auto &op=d->draw;
    assert(op.cell && op.group && op.effect && op.stage[0] && op.stage[1]);
    assert(op.spin || d->model==DV_25);
    static H initial[RAM],final[RAM];
    std::mt19937 rng(34);
    auto r=s.m_r;
    for(U ip:{op.cell,op.group,op.effect,op.stage[0],op.stage[1],op.spin}) {
        if(!ip)continue;
        for(unsigned z=0;z<500;z++) {
            U frame=0x2600;
            H *mem=d->ram,*bp=mem+frame;
            for(unsigned j=0;j<6;j++)r[j]=H(rng());
            r[6]=(rng()&0xffc0)|(ip>>16);r[7]=H(ip);
            r[5]=frame;r[0]=frame-1;
            s.m_sb=rng()&15;
            for(int j=-8;j<128;j++)bp[j]=H(rng());
            for(int j=0;j<100;j++)mem[0x500+j]=H(rng());
            H *desc=bp+60;
            desc[0]=H(rng());desc[1]=0x12;
            bp[38]=frame+60;bp[39]=0;
            U budget=0;
            const H *program=reinterpret_cast<const H *>(d->boot)+(ip-BOOT);
            if(ip==op.spin) {bp[0]=rng()%40;budget=8*(40-bp[0]);}
            if(ip==op.cell) {
                r[0]=frame;
                bp[1]=0;bp[2]=0x6000;
                bp[3]=frame+60;bp[4]=0;
                budget=47;
            }
            if(ip==op.group) {
                r[0]=frame-4;
                r[1]=H(rng());r[2]=0x10;
                mem[program[0x92]]=rng()%128;
                budget=159;
            }
            if(ip==op.effect) {
                bp[0]=H(rng());bp[1]=0x10;budget=136;
            }
            if(ip==op.stage[0] || ip==op.stage[1]) {
                H *q=bp+(program[0]&63);
                q[0]=0x500;q[2]=0x504;
                q[1]=q[3]=q[5]=q[7]=0;q[4]=rng()%8;
                if(z&1){q[0]=0x100;q[1]=2;}
                q[6]=1+rng()%12;
                budget=(1+rng()%q[6])*37;
            }
            auto start=s;
            memcpy(initial,mem,sizeof initial);
            unsigned left=d->local_run(budget);
            unsigned n=budget-left;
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
            if(left || pc!=refpc || memcmp(&s,&fast,sizeof s) || memcmp(mem,final,sizeof final)) {
                printf("span %x test %d left %u budget %u at %x / %x\n",ip,z,left,budget,pc,refpc);
                for(auto q:{start,fast,s}) {for(int j=0;j<8;j++)printf("%04x ",q.m_r[j]);printf("sb %x cost %d\n",q.m_sb,q.m_icount);}
                for(U i=0;i<RAM;i++)if(mem[i]!=final[i])printf("[%x] %04x/%04x ",i,final[i],mem[i]);
                puts("");abort();
            }
        }
    }
}

// Synthetic quads use the centre distances observed in 25th, D-Ark
// and D-3 transitions. Neither the file nor any save is written.
static void geometry(Digivice *d) {
    unsigned char old[8192];
    constexpr U offset=0x40000;
    memcpy(old,d->boot+offset,sizeof old);
    memset(d->boot+offset,0x11,sizeof old);
    d->reg(0x7300)=0x8000;d->reg(0x7301)=0x7fff;
    auto put=[&](int i,int x,int y,unsigned zoom,unsigned angle,H attr) {
        U cell=(offset+BOOT*2+i*2048)/16;
        H *s=&d->reg(0x7400+i*4);
        s[0]=H(cell);s[1]=((x-64)&1023)|(angle<<10);
        s[2]=((127-y)&1023)|(zoom<<10);s[3]=attr;
        d->reg(0x7600+i)=(cell>>16)|(32<<8);
    };
    H half=Digivice::blend_pixel(0,65535,32);
    auto quad=[&](int near,int far,int zoom) {
        for(int i=0;i<4;i++)put(i,i&1?far:near,i&2?far:near,zoom,0,0x40f1);
        d->render();
        int edge=far-(far-near)/2;
        for(int y=0;y<128;y++)for(int x=0;x<128;x++) {
            bool inside=x>=edge-(far-near) && x<edge+far-near &&
                        y>=edge-(far-near) && y<edge+far-near;
            // Even the central cross must receive exactly ONE blend.
            assert(d->pixels[y*128+x]==(inside?half:0));
        }
    };
    quad(3,124,36);
    auto decodes=d->tile_misses;
    quad(43,84,22);
    quad(42,85,23);
    assert(decodes==d->tile_misses);
    for(int i=1;i<4;++i)put(i,0,0,0,0,0xf1);
    put(0,-18,64,36,0,0xe1); // 32x64. Native width would cull it.
    d->render();
    assert(d->pixels[0]==65535 && d->pixels[13]==65535 && d->pixels[14]==0);
    for(int angle=0;angle<64;angle+=16) {
        put(0,64,64,32,angle,0xe1);
        d->render();
        int w=(angle&16)?64:32,h=(angle&16)?32:64;
        for(int y=0;y<128;++y)for(int x=0;x<128;++x) {
            bool on=std::abs(2*x-127)<w && std::abs(2*y-127)<h;
            assert(d->pixels[y*128+x]==(on?65535:0));
        }
    }
    put(0,64,64,0,0,0xe1);
    d->render();
    assert(std::count(d->pixels,d->pixels+16384,H(0))==16384);
    memcpy(d->boot+offset,old,sizeof old);
}

static int16_t sound[2][8];
static int count[2];
static void a(int16_t v) {assert(count[0]<8);sound[0][count[0]++]=v;}
static void b(int16_t v) {assert(count[1]<8);sound[1][count[1]++]=v;}

// Drive the real ROM. Compare optimized rendering with full redraws,
// no sprite cache, no display spans and no recorded CPU results.
static void compare(Digivice *d,Digivice *ref,const char *keys,U end) {
    free(ref->tiles);ref->tiles=nullptr;
    free(ref->memo);ref->memo=nullptr;ref->draw={};
    dv_square(d,true);dv_square(ref,true);
    auto out=new DvTween{};
    U frames=0,zoomed=0,rotated=0;
    size_t len=strlen(keys);
    for(U it=0;frames<end;++it) {
        assert(it<500000);
        unsigned idx=(frames-100)/10;
        char key=frames>=100 && frames%10<2 && idx<len?keys[idx]:0;
        U k=key=='a'?DV_OK:key=='r'?DV_NEXT:0;
        int rc=dv_run_video(d,250,k,4096,out);
        ref->repaint=true;
        assert(dv_run(ref,250,k,4096)==rc && rc<DV_OFF);
        assert(d->pc==ref->pc && !memcmp(d->cpu.m_core,ref->cpu.m_core,sizeof(*d->cpu.m_core)));
        count[0]=count[1]=0;
        bool enabled=dv_audio(d,8,a);
        assert(enabled==dv_audio(ref,8,b));
        assert(count[0]==count[1] && !memcmp(sound[0],sound[1],count[0]*2));
        if(rc!=DV_FRAME)continue;
        ++frames;
        assert(!memcmp(d->pixels,ref->pixels,32768));
        assert(!memcmp(d->ram,ref->ram,RAM*2));
        assert(!memcmp(d->state,ref->state,sizeof(Registers)));
        for(auto &o:d->canvas->lists[d->active_list])if(o.w) {
            zoomed+=o.zoom!=32;rotated+=o.angle!=0;
        }
    }
    assert(zoomed>0);
    printf("%s  %u frames verified, %u zooms, %u rotations\n",
        dv_title(d->model,d->edition),frames,zoomed,rotated);
    delete out;
}
int main(int argc,char **argv) {
    assert(argc>1);
    for(int i=1;i<argc;i++){
        FILE *f=fopen(argv[i],"rb");static B buf[65536];
        assert(f && fread(buf,1,sizeof buf,f)==sizeof buf);fclose(f);
        const char *why=nullptr;
        auto open=[&](){
            auto d=dv_open(argv[i],fnv(buf,sizeof buf),&why);
            assert(d);return d;
        };
        auto d=open();bool is_red=d->edition==0x25139b43;geometry(d);spans(d);dv_close(d);
        auto run=[&](const char *keys,U n){
            auto x=open(),y=open();
            compare(x,y,keys,n);dv_close(y);dv_close(x);
        };
        DvModel model=dv_model(fnv(buf,sizeof buf));
        if(model==DV_25)run("r.a.a.a.......a......r.r.r.r.a....a....r.r.a",1050);
        if(model==DV_D3)run("aaa....r..r.r.r.r.r.r.a....a....r.r.r.r.r.a",950);
        if(model==DV_ARK) {
            run("aaa....r..r.r.r.r.r.r.r.a....a....r.r.r.r.a",1250);
            if(is_red)
                run("aaa....r..r.r.r.r.r.r.r.a....a....r.r.r.r.r.r.r.r.r.r.r.r.r.r.r.r.r.r...a",1450);
        }
    }
}
