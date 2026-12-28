// SPDX-License-Identifier: GPL-3.0-or-later
// Host-only regression from the project root. Supply your own cartridges.
// g++ -std=c++20 -O2 -Wno-subobject-linkage -Icomponents/dmc -Icomponents/dmc/compat tests/digivice_r33.cpp components/dmc/isa/unsp_amalgam.cpp -o /tmp/dvr33
// /tmp/dvr33 path/to/*.bin
#include "digivice.cpp"
#include <cassert>
#include <random>
// Direct tests of native display-list spans against individual unSP operations.
static void spans(Digivice *d) {
  std::mt19937 rng(33);
  auto &s=*d->cpu.m_core;
  const auto &op=d->draw;
  static H initial[RAM],final[RAM];
  auto test=[&](U ip,unsigned slots,unsigned budget) {
    U *r=s.m_r;
    r[6]=(rng()&0xffc0)|(ip>>16);r[7]=H(ip);
    s.m_sb=rng()&15;
    auto start=s;
    memcpy(initial,d->ram,sizeof initial);
    unsigned left=d->local_run(budget);
    assert(left<budget);
    unsigned n=budget-left;
    auto fast=s;
    memcpy(final,d->ram,sizeof final);
    s=start;
    memcpy(d->ram,initial,sizeof initial);
    while(n--) {
      H instr=d->word(d->cpu.pc());
      d->cpu.add_lpc(1);
      s.m_icount=100; d->cpu.execute_one(instr);
    }
    if(memcmp(&s,&fast,sizeof s) || memcmp(d->ram,final,sizeof final)) {
      printf("fail pc %x case %d budget %d\n",ip,slots,budget);
      for(auto q:{start,fast,s}) {for(int j=0;j<8;j++)printf("%04x ",q.m_r[j]);printf("sb %x cost %d\n",q.m_sb,q.m_icount);}
      for(U i=0;i<RAM;i++)if(d->ram[i]!=final[i])printf("[%x] %04x/%04x ",i,final[i],d->ram[i]);
      puts("");exit(2);
    }
  };
  for(U ip:{op.emit,op.place,op.norm,op.small,op.wide,op.mul,op.copy,op.copy12[0],op.copy12[1],op.point,op.resize,op.offset,op.scale}) {
    assert(ip);
    for(unsigned i=0;i<1200;i++) {
      for(unsigned j=0;j<6;j++)s.m_r[j]=H(rng());
      H *bp=d->ram+0x2700;
      for(int j=-36;j<80;j++)bp[j]=H(rng());
      for(unsigned j=0;j<64;j++)d->ram[0x700+j]=H(rng());
      s.m_r[0]=0x26ff;s.m_r[5]=0x2700;
      if(ip==op.emit || ip==op.place) {
        bp[38]=0x2730;bp[39]=0;
        bp[0]=H(rng()&0xfff8);bp[1]=0x10;bp[10]=0x1100;bp[12]=0x1300;bp[11]=bp[13]=0;
        test(ip,i,ip==op.emit?216:43);
      } else if(ip==op.copy) {
        bp[6]=0x1111;bp[7]=0x10;bp[8]=0x800;bp[9]=0;bp[10]=24;
        test(ip,i,24*(1+rng()%24));
      } else if(ip==op.copy12[0]||ip==op.copy12[1]) {
        bp[0]=0x700;bp[1]=0;bp[2]=0x710;bp[3]=bp[4]=bp[5]=bp[7]=0;bp[6]=12;
        test(ip,i,396);
      } else if(ip==op.scale) {
        s.m_r[1]=i&1;
        bp[1]=rng()%40;
        test(ip,i,46+rng()%420);
      } else {
        s.m_r[0]=0x2700;
        bp[1]=0;bp[2]=0x6000; // finish at a PC outside the fast decoder
        unsigned size=0;
        if(ip==op.norm) {if(i&1)bp[4]=0;size=18;}
        else if(ip==op.mul)size=17;
        else if(ip==op.small||ip==op.wide) {bp[3]=0x700;bp[4]=0;d->ram[0x700]=0;size=144;}
        else {
          bp[3]=0x700;bp[4]=0;size=681;
          if(ip==op.point){bp[5]=0x710;bp[6]=0;bp[7]=0x720;bp[8]=0;}
        }
        test(ip,i,size);
      }
    }
  }
}

static void blends() {
    std::mt19937 rng(64);
    auto rgb=[](U v) {return H(((v&0x7fe0)<<1)|((v>>4)&32)|(v&31));};
    for(U a=0;a<=64;a++)for(int i=0;i<4096;i++) {
        U bg=rng()&32767,fg=rng()&32767,expected=0;
        for(U k:{0,5,10}) {
            U c=((bg>>k)&31)*(64-a)+((fg>>k)&31)*a;
            expected|=((c+32)>>6)<<k;
        }
        assert(Digivice::blend_pixel(rgb(bg),rgb(fg),a)==rgb(expected));
    }
    for(U bank=0;bank<16;bank++)for(U depth=0;depth<4;depth++) {
        U n=1u<<(2*(depth+1));
        for(U group=0;group<16;group++) {
            bool touches=false;
            for(U i=0;i<n;i++)if((bank+i/16)%16==group)touches=true;
            assert(Digivice::affected((bank<<8)|depth,1u<<group)==touches);
        }
    }
}

static H pcm[2][8];
static U n0,n1;
static void sound0(int16_t v) {assert(n0<8);pcm[0][n0++]=H(v);}
static void sound1(int16_t v) {assert(n1<8);pcm[1][n1++]=H(v);}

// Compare native and interpolated rendering against full, uncached
// composition. Compare game state and both PCM channels every slice.
static void evolution(Digivice *d,Digivice *ref) {
    constexpr char keys[]="aaa....r..r.r.r.r.r.r.a....a....r.r.r.r.r.a";
    free(ref->tiles);ref->tiles=nullptr;ref->draw={};
    d->staging=static_cast<B *>(malloc(PAGE));assert(d->staging);
    assert(d->capacity==SLOTS);
    auto motion=new DvTween{};
    U frame=0,bright=0,changes=0,last=0;
    U start=0,stop=0;
    for(U it=0;frame<940;it++) {
        assert(it<250000);
        U idx=frame<100?sizeof keys:(frame-100)/10;
        char k=idx<sizeof keys && frame%10<2?keys[idx]:0;
        U key=k=='a'?DV_OK:k=='r'?DV_NEXT:0;
        int rc=dv_run_video(d,250,key,4096,motion);
        ref->repaint=true;
        assert(rc==dv_run(ref,250,key,4096) && rc<DV_OFF);
        assert(!memcmp(d->cpu.m_core,ref->cpu.m_core,sizeof(*d->cpu.m_core)));
        n0=n1=0;
        bool active=dv_audio(d,8,sound0);
        assert(active==dv_audio(ref,8,sound1));
        assert(n0==n1 && !memcmp(pcm[0],pcm[1],n0*sizeof(H)));
        if(rc!=DV_FRAME)continue;
        ++frame;
        assert(!memcmp(d->ram,ref->ram,RAM*sizeof(H)));
        assert(!memcmp(d->pixels,ref->pixels,DV_SIDE*DV_SIDE*sizeof(H)));
        if(frame==764)start=it;
        if(frame==853)stop=it;
        if(frame>=764 && frame<853) {
            U value=fnv(d->pixels,DV_SIDE*DV_SIDE*sizeof(H));
            if(frame>764 && last!=value)++changes;
            last=value;
            bright+=std::count(d->pixels,d->pixels+DV_SIDE*DV_SIDE,H(65535))>=16000;
        }
    }
    if(d->model==DV_D3 && d->edition==0) {
        assert(changes>=80 && bright>0 && bright<=8);
        assert(stop-start>=17795 && stop-start<=17805);
    }
    auto stats=dv_stats(d);
    printf("%s: 940 frames verified, %u KiB page cache, %u reads, %u decodes, %u bright, %u changes\n",
        dv_title(d->model,d->edition),stats.cache_kib,stats.page_reads,stats.misses,bright,changes);
    delete motion;
}

int main(int argc,char **argv) {
    assert(argc>=2);
    blends();
    bool done[4]={};
    for(int i=1;i<argc;i++) {
        FILE *f=fopen(argv[i],"rb");static B buf[65536];
        assert(f && fread(buf,1,sizeof buf,f)==sizeof buf);fclose(f);
        const char *why;
        U fp=fnv(buf,sizeof buf);
        auto d=dv_open(argv[i],fp,&why);
        assert(d);
        if(!done[d->model]) {
            done[d->model]=true;
            spans(d);
            dv_close(d);
            d=dv_open(argv[i],fp,&why);
        }
        auto ref=dv_open(argv[i],fp,&why);assert(d && ref);
        evolution(d,ref);
        dv_close(d);dv_close(ref);
    }
}
