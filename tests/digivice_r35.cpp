// SPDX-License-Identifier: GPL-3.0-or-later
// Run from the project root with your own cartridges.
// g++ -std=c++20 -O2 -Wno-subobject-linkage -Icomponents/dmc -Icomponents/dmc/compat tests/digivice_r35.cpp components/dmc/isa/unsp_amalgam.cpp -o /tmp/dvr35
// /tmp/dvr35 path/to/*.bin
#include "digivice.cpp"
#include <random>
#include <cassert>
static void spans(Digivice *d) {
    auto &s=*d->cpu.m_core;
    const auto &op=d->draw;
    assert(op.record && op.children && op.scan && op.cells && op.find && op.slots);
    static H initial[RAM],final[RAM];
    std::mt19937 rng(35);
    auto r=s.m_r;
    // Every shortcut must agree with the normal decoder including
    // stack scratch, flags, shift buffer and the exact last instruction.
    const U spans[]={op.text,op.center[0],op.center[1],op.center[2],op.children,
                     op.record,op.scan,op.slots,op.find,op.cells,op.cells+0x20f};
    const U limits[]={56,61,61,61,98,148,20,43,61,99,14};
    for(unsigned which=0;which<sizeof(spans)/sizeof(*spans);which++) {
        U ip=spans[which],limit=limits[which];
        assert(ip>=BOOT && (ip==op.cells+0x20f || op.has_bp(ip)));
        for(unsigned z=0;z<500;z++) {
            U frame=0x2600;
            H *mem=d->ram,*bp=mem+frame;
            for(unsigned j=0;j<6;j++)r[j]=H(rng());
            r[6]=(rng()&0xffc0)|(ip>>16);r[7]=H(ip);
            r[5]=frame;r[0]=frame-1;
            s.m_sb=rng()&15;
            for(int j=-8;j<128;j++)bp[j]=H(rng());
            const H *p=reinterpret_cast<const H *>(d->boot)+ip-BOOT;
            unsigned expected=0;
            if(ip==op.text || ip==op.center[0] || ip==op.center[1] || ip==op.center[2]) {
                U node=p[0]&63;
                bp[node]=frame+60;bp[node+1]=0;bp[66]=0x1234;bp[67]=1;
                bp[ip==op.text?node-9:22]=rng()%80+1;bp[node-10]=z&1;
            }
            if(ip==op.record) {
                bp[0]=rng()%80;bp[1]=rng()%12;
                bp[7]=frame+20;bp[8]=0;
                H *rec=mem+p[8]+bp[1]*8;
                for(int k=0;k<6;k++)rec[k]=H(rng());
                rec[6]=rng()%50000;rec[7]=1;
                expected=148;
            }
            if(ip==op.children) {
                H *idx=bp+(d->model==DV_25?2:4),*t=bp+(d->model==DV_25?14:18);
                bp[0]=0x200;bp[1]=0;mem[0x214]=0x300;mem[0x215]=0;
                mem[0x304]=1;mem[0x305]=0;mem[0x30a]=0x400;mem[0x30b]=0;
                idx[0]=idx[1]=0;
                mem[0x41e]=t[15]+(z%3!=2);mem[0x41f]=t[16]+(z%3==0);
                expected=z%3==0?94:z%3==1?98:90;
            }
            if(ip==op.scan) {
                bp[0]=0x9000;bp[1]=0;bp[5]=d->word(0x9000)^1;
                expected=20;
            }
            if(ip==op.slots) {
                bp[1]=0x100;bp[2]=0;bp[3]=rng()%16;
                H *row=mem+0x100+4*bp[3]+1;
                row[2]=z%3==1;row[3]=z%3==2;
                expected=z%3==0?43:z%3==1?38:33;
            }
            if(ip==op.find) {
                bp[0]=0x200;bp[1]=0;bp[2]=rng()%16;
                for(int j=0;j<4;j++)mem[0x200+j]=mem[p[5]+j]=H(rng());
                if(z%5<4)mem[0x200+z%5]^=1;
                expected=z%5<4?40+7*(z%5):55;
            }
            if(ip==op.cells+0x20f) {expected=14;mem[p[2]]=H(rng());}
            if(ip==op.cells) {
                bp[0]=0x9000;bp[1]=0;bp[4]=1;
                bp[38]=frame+60;bp[39]=0;
                mem[p[12]]=rng()%100;
                if(z%5==0) {bp[4]=0;expected=7;}
                if(z%5==1) {mem[p[12]]=p[15]+1;expected=14;}
                if(z%5==2) {bp[73]&=~0x200;expected=70;}
                if(z%5>=3) {
                    // Cross each signed clip boundary, including wrap.
                    bp[73]|=0x200;
                    bp[5]=bp[6]=0;
                    if(z%5==3) {
                        bp[2]=bp[3]=16;
                        bp[69]=H(int(rng()%190)-95-mem[p[47]]);
                        bp[70]=H(240+mem[p[47]+1]+30-int(rng()%200));
                    }
                }
            }
            auto start=s;
            memcpy(initial,mem,sizeof initial);
            unsigned n=ip==op.cells+0x20f?limit-d->local_run(limit):
                       d->native_bp(ip,r[6],p[0],limit);
            assert(n && n<=limit && (!expected || n==expected));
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
    U frames=0;
    std::mt19937 rng(35);
    size_t len=strlen(keys);
    for(U it=0;frames<end;++it) {
        assert(it<500000);
        unsigned idx=(frames-100)/10;
        char key=frames>=100 && frames%10<2 && idx<len?keys[idx]:0;
        U k=key=='a'?DV_OK:key=='r'?DV_NEXT:0;
        // Vary the end of each slice so a loop or call can straddle it.
        unsigned slice=1+rng()%7193;
        int rc=dv_run_video(d,250,k,slice,out);
        ref->repaint=true;
        assert(dv_run(ref,250,k,slice)==rc && rc<DV_OFF);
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
    }
    delete out;
    printf("%s: %u menu frames checked\n",dv_title(d->model,d->edition),frames);
}
int main(int argc,char **argv) {
    assert(argc>1);
    for(int i=1;i<argc;i++) {
        FILE *f=fopen(argv[i],"rb");static B buf[65536];
        assert(f && fread(buf,1,sizeof buf,f)==sizeof buf);fclose(f);
        const char *why=nullptr;
        auto open=[&](){
            auto d=dv_open(argv[i],fnv(buf,sizeof buf),&why);
            assert(d);return d;
        };
        auto d=open();spans(d);dv_close(d);
        auto x=open(),y=open();
        switch(x->model) {
        case DV_ARK:compare(x,y,"aaa....r..r.r.r.r.r.r.r.a....a....r.r.r.r.r.r.r.r.r.r.r.r.r.r.r.r.r.r.r.",750);break;
        case DV_25:compare(x,y,"r.a.a.a.......a......r.r.r.r.a....a....r.r.r.r.r.r.r.",600);break;
        default:compare(x,y,"aaa....r..r.r.r.r.r.r.a....a....r.r.r.r.r.a",450);break;
        }
        dv_close(y);dv_close(x);
    }
}
