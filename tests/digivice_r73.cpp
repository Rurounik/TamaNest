// SPDX-License-Identifier: GPL-3.0-or-later
// g++ -std=c++20 -O2 -Wno-subobject-linkage -Icomponents/dmc -Icomponents/dmc/compat tests/digivice_r73.cpp components/dmc/isa/unsp_amalgam.cpp -o /tmp/dvr73
// /tmp/dvr73 your-d-ark.bin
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
 std::map<U,U> ok,skip;
 std::mt19937 rand(73);

 const U sites[]={
      0x113f4,0x11408,0x1141c,0x11431,0x11446,0x1145b,
      0x1204a,0x1205a,0x1206a,0x1207b,0x1208c,
      0x11395,0x1d629,0x31d04,0xfedf,
      0x1d7e8,0x1d812,0x1d82e,0x1d85f,0x3158f,0x315af,
      0xff49,0x31d6f,0x280f0,0x28291,0x4b8f8,0x289ea};
 for(U site:sites)for(int trial=0;trial<6000;trial++){
     auto &s=*d->cpu.m_core,&b=*ref->cpu.m_core;
     U bp=0x2100,sp=0x20f0;
     for(int i=-80;i<80;i++)d->ram[bp+i]=rand();
     for(int i=0;i<150;i++)d->ram[0x100+i]=rand();
     for(int i=0;i<6;i++)s.m_r[i]=H(rand());
     s.m_sb=rand()&15;
     s.m_r[6]=(H(rand())&0xffc0)|(site>>16);s.m_r[7]=H(site);
     s.m_r[0]=sp;
     H *p=d->ram+bp;
     if(site>=0x113f4 && site<=0x1208c) {
       s.m_r[5]=bp;s.m_r[0]=bp-5;
       int base=site<0x12000?76:33;
       p[base]=0x100;p[base+1]=0;
       if(trial%4<3)d->ram[0x108]=trial%4==0?0:trial%4==1?1:0x7fff;
     }else if(site>=0x1d629 && site<=0x1d85f){
       s.m_r[5]=bp;s.m_r[0]=bp-(site==0x1d812?5:site==0x1d85f?3:1);
       p[0]=0x100;p[1]=0;p[2]=0x130;p[3]=0;
       if(site==0x1d82e){s.m_r[2]=trial%5?0:(rand()&127);s.m_r[3]=s.m_r[4]=0;}
     }else if(site==0x315af || site==0x3158f) {
       if(site==0x315af){s.m_r[5]=bp;s.m_r[0]=bp-6;}
       else s.m_r[0]=bp+16;
       p[19]=0x100;p[20]=0;
     }else if(site==0xff49||site==0x31d6f){
        s.m_r[5]=bp;s.m_r[0]=bp-5;
        unsigned n=site==0xff49?6:8;
        p[3+n]=0x100;p[4+n]=0;
     }else{
       d->ram[sp+3]=0x100;d->ram[sp+4]=0;
       if(site==0x31d04 && trial%3==0)d->ram[0x108]=d->ram[0x10a];
       if(trial%3==1)d->ram[0x10c]=d->ram[0x10e]=d->ram[0x10a];
       if(site==0x28291)d->ram[0x10b]=trial%2?0x800:d->ram[0x10b]&0xffc0;
       if(site==0x289ea){d->ram[sp+3]=rand()%0x28f;d->ram[sp+4]=1;}
     }
     b=s;memcpy(ref->ram,d->ram,2*RAM);
     U *r=s.m_r,ip=d->cpu.pc(),start=ip,at=ip,sr=r[6];int cost=0;
     const U limit=trial%4?500:rand()%150;
     U used=0;
     if(ip>=0x113f4 && ip<=0x1208c)used=d->next_channel(r,sr,s.m_sb,ip,at,cost,limit);
     else if(ip==0x11395 || ip==0x280f0 || ip==0x28291 || ip==0x289ea || ip==0x4b8f8)
       used=d->selector_entry(r,sr,s.m_sb,ip,at,cost,limit);
     else if(ip>=0x1d629 && ip<=0x1d85f)used=d->selector_fields(r,sr,s.m_sb,ip,at,cost,limit);
     else if(ip==0x315af || ip==0x3158f)used=d->keyframe(r,sr,s.m_sb,ip,at,cost,limit);
     else if(ip==0xff49 || ip==0x31d6f)used=d->finish_channel(r,sr,s.m_sb,ip,at,cost,limit);
     else if(ip==0x31d04 || ip==0xfedf)used=d->start_channel(r,sr,s.m_sb,ip,at,cost,limit);
     assert(used<=limit);
     if(!used){
       assert(ip==start && at==start && !cost && sr==r[6]);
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
     if(ref->pc!=at || memcmp(&b,&s,sizeof s) || memcmp(ref->ram,d->ram,2*RAM)){
       fprintf(stderr,"span %x, trial %d, used %u, last PC %x/%x\n",site,trial,used,at,ref->pc);
       return 1;
     }
     ++ok[start];
 }
 for(U addr:sites) {
     assert(ok[addr] && skip[addr] && ok[addr]+skip[addr]==6000);
     printf("%x matched %u, unchanged fallbacks %u\n",addr,ok[addr],skip[addr]);
 }
 dv_close(d);dv_close(ref);
}
