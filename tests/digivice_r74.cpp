// SPDX-License-Identifier: GPL-3.0-or-later
// g++ -DDV_DIRECT_IO -std=c++20 -O2 -Wno-subobject-linkage -Icomponents/dmc -Icomponents/dmc/compat tests/digivice_r74.cpp components/dmc/isa/unsp_amalgam.cpp -o /tmp/dvr74
// /tmp/dvr74 your-digivice.bin
// Compare the fast paths with single instructions, including all scratch
// words, carries, shift state, the last cycle cost and return PC.
#include "digivice.cpp"
#include <cassert>
#include <map>
#include <random>
#include "digivice_test_rom.h"
int main(int argc,char**argv) {
 assert(argc==2);
 const U id=test_fingerprint(argv[1]);
 const char *why=nullptr;
 auto d=dv_open(argv[1],id,&why),ref=dv_open(argv[1],id,&why);
 assert(d && ref && d->draw.selector);
#ifdef DV_DIRECT_IO
 // Compare the staged reader with the buffered path across hits, random
 // seeks, sequential transfers, end of file, and radio reallocation.
 alignas(FastMemory) static B workspace[sizeof(FastMemory)];
 auto fast=dv_open_fast(argv[1],id,&why,workspace,sizeof workspace);
 assert(fast && fast->page_fd>=0 && !fast->file && ref->page_fd<0 && ref->file);
 std::mt19937 sequence(749);
 for(U i=0;i<1500;i++){
     if(i==200 || i==300)dv_radio_memory(fast,i==200);
     U first=PINNED/PAGE,total=DV_BYTES/PAGE;
     U page=i>=1498?total+i-1500:i%7?first+(sequence()%(total-first)):first+i;
     const B *left=fast->page(page*PAGE),*right=ref->page(page*PAGE);
     assert(!fast->io_error && !ref->io_error && !memcmp(left,right,PAGE));
 }
 dv_close(fast);
#endif
 std::map<U,U> ok,skip;
 std::mt19937 rand(74);

 const U sites[]={
      0x123fc,0x124af,0x25a2f,0x25a3d,0x25a51,0x25a73,
      0x25b3c,0x285b1,0x114f0,0x11574,0x12236,0x1228d,
      0x122ee,0x12413,0x12422,0x12431,0x490f3,0x4910f,
      0x4914b,0x39653,0x3965f,0x39698,0x3969f,0x125bb,
      0x125cc,0x125f6,0x5fe21,0x5fe42,0x5fe4a,0x5fecc,
      0x5fb5a,0x5fb68,0x60a2f,0x60a86};
 // Look up the verified physical PC in this revision, then compare
 // against unmodified scalar instructions at that PC.
 std::map<U,U> entry;
 for(U pc=BOOT;pc-BOOT<PINNED/2;pc++) {
     U key=d->draw.hot_key(pc);
     if(!key || (key>>19)!=0)continue;
     assert(!entry.count(key&0x7ffff));
     entry[key&0x7ffff]=pc;
 }
 const U count=d->model==DV_25?19:d->model==DV_D3?30:sizeof(sites)/sizeof(U);
 assert(entry.size()==count);
 for(U site:sites)if(entry.count(site))for(int trial=0;trial<6000;trial++){
     U actual=entry.at(site);
     auto &s=*d->cpu.m_core,&b=*ref->cpu.m_core;
     U bp=0x2100,sp=0x20f0;
     for(int i=-80;i<80;i++)d->ram[bp+i]=rand();
     for(int i=0;i<150;i++)d->ram[0x100+i]=rand();
     for(int i=0;i<6;i++)s.m_r[i]=H(rand());
     s.m_sb=rand()&15;
     s.m_r[6]=(H(rand())&0xffc0)|(actual>>16);s.m_r[7]=H(actual);
     s.m_r[0]=sp;
     H *p=d->ram+bp;
     assert(d->draw.fast_site(actual));
     s.m_r[5]=bp;
     U *regs=s.m_r;
     const U desc=d->model==DV_D3?0xff1:0xffc;
     switch(site){
     case 0x114f0:case 0x11574:
       regs[0]=bp-1;p[76]=0x100;p[77]=0;
       d->put_pair(d->ram+0x18e,0x16000+rand()%0x8400);
       d->put_pair(d->ram+0x10c,rand()%100);
       d->put_pair(p+5,0x18000+rand()%0x800);
       break;
     case 0x12236:case 0x1228d:case 0x122ee:
       regs[0]=bp-(site==0x12236?7:1);p[33]=0x100;p[34]=0;
       d->put_pair(d->ram+0x188,trial&1?0:0x300);
       d->ram[0x374]=rand()&0x7fff;
       d->put_pair(d->ram+0x186,0x230);
       d->put_pair(d->ram+0x242,0x350);
       d->ram[0x23f]=rand()%24;
       break;
     case 0x12413:case 0x12422:case 0x12431:
       regs[0]=bp-(site==0x12422?5:1);p[12]=0x100;p[13]=0;
       d->put_pair(d->ram+0x188,trial&1?0:0x300);
       d->put_pair(d->ram+0x18a,trial&2?0:0x500);
       d->put_pair(d->ram+0x18c,trial&4?0:0x600);
       d->ram[0x302]=rand()&0xdfff;
       break;
     case 0x124af:
       d->put_pair(d->ram+sp+3,0x100);d->put_pair(d->ram+0x186,0x340);
       d->ram[0x342]=rand();d->ram[0x343]=rand();d->ram[0x347]=d->ram[0x348]=0;
       d->ram[0x102]=(rand()&0xfe7f)|128;
       break;
     case 0x123fc:regs[0]=bp-6;break;
     case 0x25a2f:break;
     case 0x25a3d:regs[0]=bp-3;break;
     case 0x25a51:case 0x25a73:
       regs[0]=bp-5;regs[1]=regs[2]=0;
       d->put_pair(p+7,0x120);d->put_pair(p+11,0x130);p[5]=p[9]=0;
       d->put_pair(d->ram+0x128,0x20000);d->put_pair(d->ram+0x13a,0x30000);break;
     case 0x25b3c:
       regs[0]=bp-1;d->put_pair(p+18,0x320);d->put_pair(p+1,0x18000+rand()%100);
       p[3]=(rand()&0x7ff)|0x1000;break;
     case 0x285b1:
       regs[0]=bp-4;d->put_pair(p+51,0x100);
       d->put_pair(d->ram+0x100,0x20000+rand()%1000);
       regs[1]=rand()%1024;regs[2]=2;d->ram[0x10b]&=0xf7ff;p[53]&=0x7fff;
       break;
     case 0x490f3:case 0x4910f:case 0x4914b:
       d->reg(0x705a)=trial%9?rand()&0xff0f:0x10;
       break;
     case 0x39653:case 0x39698:
       regs[0]=bp-1;break;
     case 0x3965f:
       regs[0]=bp-3;p[8]=desc;p[9]=p[3]=0;p[2]=trial%5?0x100:desc;
       p[10]=rand()%16;regs[1]=rand()%24;
       for(U k=0;k<4;k++)d->ram[desc+k]=rand();
       break;
     case 0x3969f:
       regs[0]=bp-3;if(trial&1)p[25]=0;break;
     case 0x125bb:case 0x125cc:case 0x125f6:
       regs[0]=bp-(site==0x125bb?3:5);
       p[d->model==DV_ARK?50:49]=0x100;p[d->model==DV_ARK?51:50]=0;break;
     case 0x5fe21:
       for(U j=0;j<trial%5;j++)d->ram[sp+10-j]=0;
       break;
     case 0x5fe42:regs[0]=bp-5;break;
     case 0x5fe4a:regs[0]=bp-9;p[1]=1+rand()%56;regs[1]=rand()%65;break;
     case 0x5fb5a:regs[0]=bp-1;regs[4]=rand()%56;regs[3]=rand()%65;break;
     case 0x5fecc:case 0x5fb68:regs[0]=bp-6;break;
     case 0x60a2f:break;
     case 0x60a86:regs[0]=bp-1;break;
     }
     if(trial%47==0)regs[0]=0;
     memcpy(ref->state,d->state,sizeof *ref->state);
     b=s;memcpy(ref->ram,d->ram,2*RAM);
     U *r=s.m_r,ip=d->cpu.pc(),start=ip,at=ip,sr=r[6];int cost=0;
     const U limit=trial%4?500:rand()%150;
     U used=d->shared_block(d->draw.hot_key(ip),r,sr,s.m_sb,ip,at,cost,limit);
     assert(used<=limit);
     if(!used){
       assert(ip==start && at==start && !cost && sr==r[6]);
       assert(!memcmp(ref->state,d->state,sizeof *ref->state));
       assert(!memcmp(&b,&s,sizeof s) && !memcmp(ref->ram,d->ram,2*RAM));
       ++skip[start];continue;
     }
     s.m_icount=100-cost;r[6]=(sr&0xffc0)|(ip>>16);r[7]=H(ip);
     for(U i=0;i<used;i++){
       ref->pc=ref->cpu.pc();
       H word=ref->word(ref->pc);
       ref->cpu.add_lpc(1);
       b.m_icount=100;
       ref->cpu.execute_one(word);
     }
     if(memcmp(ref->state,d->state,sizeof *ref->state) || ref->pc!=at || memcmp(&b,&s,sizeof s) || memcmp(ref->ram,d->ram,2*RAM)){
       fprintf(stderr,"span %x, trial %d, used %u, last PC %x/%x\n",site,trial,used,at,ref->pc);
       return 1;
     }
     ++ok[start];
 }
 for(auto [tag,addr]:entry) {
     (void)tag;
     assert(ok[addr] && skip[addr] && ok[addr]+skip[addr]==6000);
     printf("%x matched %u, unchanged fallbacks %u\n",addr,ok[addr],skip[addr]);
 }
 dv_close(d);dv_close(ref);
}
