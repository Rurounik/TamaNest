#pragma once
#include <stdint.h>
#include <string.h>
// SPL61X model for the supplied 96 KiB F_D-Power EU101 ROM.
// Peripheral behavior cross-checked against BrickEmuPy GPL191X and its EU101 profile.
// Independent C++ CPU decoder; timing expressed in master clock cycles (Q12).
struct DPowerCore {
 static constexpr uint32_t ROM_SIZE=98304, Q=4096, SUB=275000, HZ=2200000;
 const uint8_t *rom=nullptr;
 struct State {
  uint8_t ram[0x340],a,x,y,sp,p,bank,dir[3],out[3],in[3],wakeMask,wake,req,imask,tc,tb,nmi,clk,lcd,div,run,ac[2],ad[2];
  uint16_t pc,t[2],pre[2]; uint32_t count64;
  int64_t phase[2],phase64,phase128,phase2k,credit;
  uint32_t instructions,illegal; uint16_t faultPC; uint8_t faultOp, frac;
 } s{};
 // Host-only hooks: never part of State or the existing save ABI.
 struct LinkHooks {
   void *context;
   uint8_t (*readCD)(void*,uint8_t);
   void (*writeCD)(void*,uint8_t,uint8_t,bool);
 };
 const LinkHooks *linkHooks=nullptr;
 bool linkArmed=false,linkSession=false,linkBlocked=false,linkEntry=false;
 // Observe receiver's own RTS paths, not a guessed PC after a host slice.
 uint32_t linkRxGood=0,linkRxBad=0;
 uint16_t linkRxWord=0;
 // EU101 bank 1: B775 transmitter, B872 receiver, B956 delay;
 // callers with CD direction 4C are link receive/handshake loops.
 bool linkScope()const{
   if(s.bank!=1)return false;
   const uint16_t pc=s.pc;
   if(pc>=0xb775&&pc<0xb95c)return true;
   // Actual EU101 CD0 handshake blocks, including setup of direction 0D.
   // Do not depend on direction 4C: the initiating path starts in output
   // mode. Exclude the menu preparation / dispatcher before these blocks.
   return (pc>=0xb607&&pc<0xb72b)||(pc>=0xccc1&&pc<0xcd49)||
          (pc>=0xd2fa&&pc<0xd78f);
 }
 bool linkTxScope()const{return s.bank==1&&s.pc>=0xb775&&s.pc<0xb872;}
 bool linkPortScope()const{return linkSession&&linkScope();}

 enum {F_C=1,F_Z=2,F_I=4,F_D=8,F_B=16,F_V=64,F_N=128};
 uint32_t mapped(uint16_t a)const{return ((a&0x7fff)+((a&0x8000)?uint32_t(s.bank)*0x8000:0))%ROM_SIZE;}
 uint8_t raw(uint16_t a)const{uint32_t m=mapped(a);return m>=0x40&&m<0x380?s.ram[m-0x40]:rom[m];}
 uint8_t port(int i)const{return (s.in[i]&~s.dir[i])|(s.out[i]&s.dir[i]);}
 void init(const uint8_t*r){rom=r;memset(&s,0,sizeof s);memcpy(s.ram,r+0x40,sizeof s.ram);s.p=F_I;s.div=2;s.run=1;s.clk=0x80;s.pc=r[0x7ffc]|(r[0x7ffd]<<8);}
 uint8_t read(uint16_t a)const{if(a>=0x40)return raw(a);switch(a){case 2:return port(0);case 3:{uint8_t v=port(1);if(!(s.dir[1]&1U)&&linkArmed&&linkScope()){
   if(linkBlocked)return v|1U; // failed physical session: idle, never a fabricated start pulse
   if(linkHooks&&linkPortScope())return linkHooks->readCD(linkHooks->context,v);
  }return v;}case 4:return port(2);case 7:return s.bank;case 8:return s.wake;case 10:return s.count64;case 13:return s.req;case 0x12:return s.t[1];case 0x13:return s.t[1]>>8;case 0x15:return s.t[0];case 0x16:return s.t[0]>>8;case 0x1a:return s.ac[0];case 0x1b:return s.ac[1];default:return 0;}}
 void ov0(){s.req|=0x40;s.wake|=s.wakeMask&4;}
 void inc0(){if(++s.t[0]==0){s.t[0]=s.pre[0];ov0();}}
 void updateExternal(){if((s.tc&0x1f)==0x14&&(port(1)&1))inc0();}
 void write(uint16_t a,uint8_t v){if(a>=0x40&&a<0x380){s.ram[a-0x40]=v;return;}switch(a){case 0:s.dir[1]=v;updateExternal();if(linkHooks&&linkPortScope())linkHooks->writeCD(linkHooks->context,s.dir[1],s.out[1],linkTxScope());break;case 1:s.dir[0]=v;break;case 2:s.out[0]=v;break;case 3:s.out[1]=v;updateExternal();if(linkHooks&&linkPortScope())linkHooks->writeCD(linkHooks->context,s.dir[1],s.out[1],linkTxScope());break;case 4:s.out[2]=v;break;case 6:s.dir[2]=v&0xfe;break;case 7:s.bank=v&7;break;case 8:s.wakeMask=v;s.wake&=v;break;case 9:s.run=0;break;case 10:s.tb=v;updateExternal();break;case 11:s.tc=v;updateExternal();break;case 12:s.clk=v;break;case 13:s.imask=v;s.req=0;break;case 16:s.ad[0]=v;break;case 17:s.ad[1]=v;break;case 18:s.pre[1]=(s.pre[1]&0xff00)|v;break;case 19:s.pre[1]=(s.pre[1]&255)|(v<<8);s.t[1]=s.pre[1];break;case 21:s.pre[0]=(s.pre[0]&0xff00)|v;break;case 22:s.pre[0]=(s.pre[0]&255)|(v<<8);s.t[0]=s.pre[0];break;case 24:s.req&=~v;break;case 25:s.nmi=v;break;case 26:s.ac[0]=v;break;case 27:s.ac[1]=v;break;case 31:s.div=2<<(v&3);break;case 32:s.lcd=v;break;default:break;}}
 void input(int i,uint8_t mask,bool high){uint8_t old=port(i);if(high)s.in[i]|=mask;else s.in[i]&=~mask;if(i==1){if((old&2)&&!(port(i)&2))s.req|=1;updateExternal();}if(i==2&&(port(i)&mask))s.wake|=s.wakeMask&1;}
 uint8_t fetch(){return raw(s.pc++);} uint16_t word(){uint8_t l=fetch();return l|(uint16_t(fetch())<<8);} uint16_t zpword(uint8_t a){return read(a)|(uint16_t(read(uint8_t(a+1)))<<8);}
 void push(uint8_t v){write(0x100|s.sp--,v);} uint8_t pop(){return read(0x100|++s.sp);}
 void interrupt(uint16_t vector,bool irq){push(s.pc>>8);push(s.pc);push(s.p);if(irq)s.p|=F_I;uint32_t m=vector|((s.pc&0x8000)?uint32_t(s.bank)*0x8000:0);s.pc=rom[m%ROM_SIZE]|(uint16_t(rom[(m+1)%ROM_SIZE])<<8);}
 void flag(int f,bool b){s.p=b?s.p|f:s.p&~f;} uint8_t nz(uint8_t v){flag(F_N,v&128);flag(F_Z,v==0);return v;}
 void cmp(uint8_t a,uint8_t b){flag(F_C,a>=b);nz(a-b);}
 void adc(uint8_t v){int a=s.a,c=s.p&F_C,r=a+v+c;if((s.p&F_D)&&((a&15)+(v&15)+c>9))r+=6;flag(F_V,(~(a^v)&(a^r)&128)!=0);flag(F_N,r&128);if((s.p&F_D)&&r>0x99)r+=0x60;flag(F_Z,uint8_t(r)==0);flag(F_C,r>255);s.a=r;}
 void sbc(uint8_t v){int a=s.a,b=!(s.p&F_C),r=a-v-b;if(s.p&F_D){if((a&15)-(v&15)-b<0)r-=6;if(r<0)r-=0x60;}flag(F_V,((a^v)&(a^r)&128)!=0);flag(F_C,r>=0);s.a=nz(r);}
 uint8_t shift(int op,uint8_t v){int c=s.p&F_C,r=v;switch(op){case 0:r=v<<1;flag(F_C,r>255);break;case 1:r=(v<<1)|c;flag(F_C,r>255);break;case 2:flag(F_C,v&1);r=v>>1;break;case 3:flag(F_C,v&1);r=(v>>1)|(c<<7);break;}return nz(r);}
 int branch(bool b){int8_t d=fetch();if(!b)return 2;uint16_t old=s.pc;s.pc+=d;return 3+((old^s.pc)>255);}
 int execute(uint8_t op){uint16_t a=0,base=0;uint8_t v;int n=0;bool cross=false;
 // Eight ALU groups, with the eight common addressing modes.
 if((op&3)==1){int f=op>>5,m=(op>>2)&7;if(f==4&&m==2)goto bad;switch(m){case 0:a=zpword(uint8_t(fetch()+s.x));n=6;break;case 1:a=fetch();n=3;break;case 2:a=s.pc++;n=2;break;case 3:a=word();n=4;break;case 4:base=zpword(fetch());a=base+s.y;n=(f==4)?6:4+((a^base)>255);break;case 5:a=uint8_t(fetch()+s.x);n=4;break;case 6:base=word();a=base+s.y;n=f==4?5:4+((a^base)>255);break;case 7:base=word();a=base+s.x;n=f==4?5:4+((a^base)>255);break;}if(f==4){write(a,s.a);return n;}v=read(a);switch(f){case 0:s.a=nz(s.a|v);break;case 1:s.a=nz(s.a&v);break;case 2:s.a=nz(s.a^v);break;case 3:adc(v);break;case 5:s.a=nz(v);break;case 6:cmp(s.a,v);break;case 7:sbc(v);break;}return n;}
 // Branch, stack, control and transfer instructions.
 switch(op){case 0x00:s.p|=F_B;interrupt(0x7ffe,true);return 7;case 0x08:push(s.p);return 3;case 0x10:return branch(!(s.p&F_N));case 0x18:flag(F_C,0);return 2;case 0x20:a=word();base=s.pc-1;push(base>>8);push(base);s.pc=a;return 6;case 0x28:s.p=pop()&0xdf;return 4;case 0x30:return branch(s.p&F_N);case 0x38:flag(F_C,1);return 2;case 0x40:s.p=pop()&0xdf;v=pop();s.pc=v|(uint16_t(pop())<<8);return 6;case 0x48:push(s.a);return 3;case 0x4c:s.pc=word();return 3;case 0x50:return branch(!(s.p&F_V));case 0x58:flag(F_I,0);return 2;case 0x60:v=pop();s.pc=(v|(uint16_t(pop())<<8))+1;return 6;case 0x68:s.a=nz(pop());return 4;case 0x6c:a=word();s.pc=read(a)|(uint16_t(read(uint16_t(a+1)))<<8);return 5;case 0x70:return branch(s.p&F_V);case 0x78:flag(F_I,1);return 2;case 0x88:s.y=nz(s.y-1);return 2;case 0x8a:s.a=nz(s.x);return 2;case 0x90:return branch(!(s.p&F_C));case 0x98:s.a=nz(s.y);return 2;case 0x9a:s.sp=s.x;return 2;case 0xa8:s.y=nz(s.a);return 2;case 0xaa:s.x=nz(s.a);return 2;case 0xb0:return branch(s.p&F_C);case 0xb8:flag(F_V,0);return 2;case 0xba:s.x=nz(s.sp);return 2;case 0xc8:s.y=nz(s.y+1);return 2;case 0xca:s.x=nz(s.x-1);return 2;case 0xd0:return branch(!(s.p&F_Z));case 0xd8:flag(F_D,0);return 2;case 0xe8:s.x=nz(s.x+1);return 2;case 0xea:return 2;case 0xf0:return branch(s.p&F_Z);case 0xf8:flag(F_D,1);return 2;}
 // Shift / rotate / inc / dec / X register operations.
 if((op&3)==2){int f=op>>5,m=(op>>2)&7;if(m==2&&f<4){s.a=shift(f,s.a);return 2;}if(m==0&&f==5){s.x=nz(fetch());return 2;}if(m==1){a=fetch();n=3;}else if(m==3){a=word();n=4;}else if(m==5){a=uint8_t(fetch()+((f==4||f==5)?s.y:s.x));n=4;}else if(m==7&&f!=4){base=word();a=base+(f==5?s.y:s.x);cross=(a^base)>255;n=4;}else goto bad;if(f==4){write(a,s.x);return n;}if(f==5){s.x=nz(read(a));return n+cross;}v=read(a);if(f<4)v=shift(f,v);else v=nz(v+(f==6?-1:1));write(a,v);return n+2+(m==7);}
 switch(op){case 0x24:case 0x2c:a=op==0x24?fetch():word();v=read(a);flag(F_Z,!(s.a&v));flag(F_N,v&128);flag(F_V,v&64);return op==0x24?3:4;case 0x84:write(fetch(),s.y);return 3;case 0x8c:write(word(),s.y);return 4;case 0x94:write(uint8_t(fetch()+s.x),s.y);return 4;case 0xa0:s.y=nz(fetch());return 2;case 0xa4:s.y=nz(read(fetch()));return 3;case 0xac:s.y=nz(read(word()));return 4;case 0xb4:s.y=nz(read(uint8_t(fetch()+s.x)));return 4;case 0xbc:base=word();a=base+s.x;s.y=nz(read(a));return 4+((a^base)>255);case 0xc0:cmp(s.y,fetch());return 2;case 0xc4:cmp(s.y,read(fetch()));return 3;case 0xcc:cmp(s.y,read(word()));return 4;case 0xe0:cmp(s.x,fetch());return 2;case 0xe4:cmp(s.x,read(fetch()));return 3;case 0xec:cmp(s.x,read(word()));return 4;}
 bad:s.illegal++;s.faultPC=s.pc-1;s.faultOp=op;return 2;
 }
 uint64_t div1()const{return s.tc&0x40?SUB:Q;}
 uint64_t div0()const{if(!(s.tc&16))return (s.tc&32)?div1()*(65536u-s.pre[1]):Q;int a=s.tc&3,b=(s.tc>>2)&3;uint64_t d=a==3?SUB:Q;uint32_t h=15u>>(s.tb&3);if(a==2||a==3){if(b==1||(b==0&&(port(1)&2)))return d;if(b==2)return d*512*h;if(b==3)return d*256;}else if(a==1||(port(1)&1)){if(b==2)return SUB*512ULL*h;if(b==3)return SUB*256ULL;}return 0;}
 void timers(uint32_t dt){if(s.tc&128){uint64_t ds[2]={div0(),div1()};for(int j=0;j<2;j++)if(ds[j]){s.phase[j]-=dt;while(s.phase[j]<=0){s.phase[j]+=ds[j];if(++s.t[j]==0){s.t[j]=s.pre[j];if(j==0)ov0();else if(s.nmi&1)s.req|=32;else if(s.run)interrupt(0x7ffa,false);}}}}s.phase64-=dt;while(s.phase64<=0){s.phase64+=SUB*512ULL;++s.count64;if(!(s.count64&(15u>>(s.tb&3)))){s.req|=16;s.wake|=s.wakeMask&8;}if(!(s.count64&(s.tb&128?63:31))){s.req|=8;s.wake|=s.wakeMask&2;}}s.phase128-=dt;while(s.phase128<=0){s.phase128+=SUB*256ULL;s.req|=4;}s.phase2k-=dt;while(s.phase2k<=0){s.phase2k+=SUB*16ULL;s.req|=2;}}
 // EU101 fixed-ROM 0957: STA $0F (ignored SFR); LDA $D3; CMP #$14; BCC $0957.
 // Only batch complete taken iterations outside electrical communication.
 // Bound by the first possible CPU interrupt (including timer1 NMI).
 // Timer ticks that cannot interrupt only update independent counters/flags.
 uint32_t fastPoll() {
   if(s.pc!=0x0957||!s.run||s.credit<=0||s.ram[0xd3-0x40]>=0x14)return 0;
   const bool irq=!(s.p&F_I);
   if(irq&&(s.req&s.imask))return 0;
   const uint32_t unit=11U*s.div*Q;
   int64_t limit=s.credit;
   if(limit>Q*2200LL*2)limit=Q*2200LL*2; // at most 2 ms of master clock
   auto before=[&](int64_t phase){if(phase<=0)limit=0;else if(phase-1<limit)limit=phase-1;};
   if(s.tc&128){
     const uint64_t d0=div0(),d1=div1();
     if(irq&&(s.imask&0x40)&&d0)before(s.phase[0]+int64_t(d0*(65535U-s.t[0])));
     if(!(s.nmi&1)||(irq&&(s.imask&0x20)))before(s.phase[1]+int64_t(d1*(65535U-s.t[1])));
   }
   if(irq){
     if(s.imask&0x18)before(s.phase64);
     if(s.imask&0x04)before(s.phase128);
     if(s.imask&0x02)before(s.phase2k);
   }
   if(limit<(int64_t)unit*2)return 0;
   const uint32_t n=uint32_t(limit)/unit,dt=n*unit;
   s.a=nz(s.ram[0xd3-0x40]);cmp(s.a,0x14);
   s.instructions+=4U*n;timers(dt);s.credit-=dt;return n;
 }
 template<bool FastNormal=false> void advance(uint32_t us){uint64_t ticks=uint64_t(us)*90112+s.frac;s.credit+=ticks/10;s.frac=ticks%10;while(s.credit>0&&!s.illegal){
  if(linkArmed){const bool scope=linkScope();if(!scope)linkBlocked=false;
    if(scope&&!linkSession&&!linkBlocked){linkEntry=true;return;}
    // Stop before executing anything outside the physical exchange; host releases OE.
    if(!scope&&linkSession)return;
  }
  if(linkSession&&s.run&&s.bank==1){
    if(s.pc==0xb952){++linkRxGood;linkRxWord=uint16_t(s.ram[0xb0-0x40])|(uint16_t(s.ram[0xb1-0x40])<<8);}
    else if(s.pc==0xb955)++linkRxBad;
  }
  // EU101 B958: INX; BNE B958. The taken loop costs exactly five CPU
  // cycles. Batch only complete taken iterations, never the final branch.
  // No IRQ can intervene; an unmasked timer1 NMI prevents batching.
  // Timer phases, X, NZ, credit and instruction count remain exact.
  if(linkSession&&s.run&&s.bank==1&&s.pc==0xb958&&(s.p&F_I)&&
     (!(s.tc&128)||(s.nmi&1))&&s.x!=255){
    const uint32_t unit=5U*s.div*Q;
    uint32_t n=(uint32_t)(s.credit/unit),max=255U-s.x;
    if(n>max)n=max;
    if(n){const uint32_t dt=n*unit;s.x=nz(s.x+n);s.instructions+=2*n;timers(dt);s.credit-=dt;continue;}
  }
  if(FastNormal&&!linkSession&&s.pc==0x0957&&fastPoll())continue;
  uint32_t dt;if(s.run){uint8_t op=fetch();dt=execute(op)*s.div*Q;++s.instructions;timers(dt);if(!(s.p&F_I)&&(s.req&s.imask)&&op!=0x58)interrupt(0x7ffe,true);}else{dt=SUB;if(s.wake&s.wakeMask){s.run=1;s.div=2;}if(s.clk)timers(dt);}s.credit-=dt;}}
 bool pixel(unsigned x,unsigned y)const{return x<32&&y<16&&s.clk&&(s.lcd&2)&&((s.ram[0x300-0x40+y*8+x/8]>>(x&7))&1);}
 uint32_t tone()const{if(!(s.tc&128))return 0;for(int j=0;j<2;j++)if((s.ac[j]&0xc0)==0xc0&&s.ad[j]){uint64_t d=(j?div1():div0())*(65536u-s.pre[j])*2;if(d){uint64_t f=uint64_t(HZ)*Q/d;if(f>=40&&f<=12000)return f;}}return 0;}
};
