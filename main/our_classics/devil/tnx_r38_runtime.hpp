#pragma once
// TNX v3 experimental dedicated core. Only the Epson instruction subset used by
// the reconstructed ROM is implemented. Never route standard Classic BINs here.
#include <array>
#include <cstdint>
#include <algorithm>
#include <new>
#include "tnx9_reader.hpp"
#include "tnx_paging.hpp"
#include "tnx_tone.hpp"
namespace tnx9 {
class Runtime {
public:
 static constexpr uint32_t cpu_hz=1048576, rtc_hz=32, irq_period=32768;
 Reader reader; Paging paging{true}; Tone tone;
 std::array<uint8_t,4096> ram{};
 uint16_t pc=0x100,x=0,y=0; uint8_t a=0,b=0,sp=0,keys=15,factor=0;
 bool z=false,c=false,I=false,pending=false,halted=false,defer=false,fault=false;
 uint64_t cycles=0,nextirq=32768,irqs=0,sleepcycles=0,merged=0,sec_events=0,max_active=0,lastwake=0,audio_anchor=0;
 uint16_t minsp=256; uint16_t fault_pc=0,fault_opcode=0;
 std::array<uint8_t,512> lcd{}; // published only at a completed HALT
 uint64_t frame_generation=0;
 bool load(const uint8_t* image,size_t size){this->~Runtime(); new (this) Runtime(); if(!reader.load(image,size)||reader.version()!=3||reader.code_words()!=32768){this->~Runtime(); new (this) Runtime();fault=true;return false;}return true;}
 void buttons(uint8_t pressed){keys=uint8_t(15^(pressed&7));} // A=4 B=2 C=1, active low
 uint8_t read(uint16_t n){
  uint8_t v=0;
  if(n==0xd09){uint64_t t=std::min<uint64_t>(15,cycles/32768-audio_anchor);audio_anchor+=t;return uint8_t(t);}
  if(reader.read(n,v)){if(reader.fault())fault=true;return v;}
  if(n==0xf40)return keys;
  if(n==0xf00){v=factor;factor=0;return v;}
  return ram[n];
 }
 void write(uint16_t n,uint8_t v){v&=15;
  if(n==0xd09){if(v)fault=true;else audio_anchor=cycles/32768;return;}
  if(reader.write(n,v)){if(reader.fault())fault=true;return;}
  tone.write(n,v);ram[n]=v;
 }
 void push(uint16_t p){for(int s=8;s>=0;s-=4){--sp;ram[sp]=(p>>s)&15;minsp=std::min<uint16_t>(minsp,sp);}}
 uint16_t pop(){uint16_t p=0;for(int i=0;i<3;++i)p|=uint16_t(ram[uint8_t(sp+i)])<<(4*i);sp+=3;return paging.ret(pc,p);}
 void timers(){while(cycles>=nextirq){factor|=1;if(nextirq%1048576==0){factor|=8;++sec_events;}if(ram[0xf10]&1){if(pending)++merged;pending=true;}nextirq+=32768;}}
 void publish(){static constexpr uint8_t seg[]={0,1,2,3,4,5,6,7,32,8,9,10,11,12,13,14,15,33,34,35,31,30,29,28,27,26,25,24,36,23,22,21,20,19,18,17,16,37,38,39,40,41,42,43,44,45,46,47,48,49,50};
  std::array<uint8_t,512> out{};for(int h=0;h<2;++h)for(unsigned j=0;j<sizeof(seg);++j)if(seg[j]<32){unsigned p=0xe00+128*h+2*j,v=ram[p]|ram[p+1]<<4;for(int r=0;r<8;++r)out[(8*h+r)*32+seg[j]]=(v>>r)&1;}
  if(out!=lcd){lcd=out;++frame_generation;}}
 // Execute a single instruction. If sleeping, advance no further than deadline.
 // Returns false on error or if the deadline has been reached while asleep.
 bool step(uint64_t deadline=UINT64_MAX){
  if(fault||!reader.active())return false;
  timers();
  if(halted&&!pending){const uint64_t t=std::min(nextirq,deadline);if(t<=cycles)return false;sleepcycles+=t-cycles;cycles=t;timers();if(!pending)return false;}
  if(pending&&I&&(halted||!defer)){push(pc);pc=paging.irq(pc,0x102);paging.complete(pc);pending=false;I=false;halted=false;++irqs;cycles+=12;lastwake=cycles;}
  if(halted){fault=true;fault_pc=pc;return false;}
  uint16_t o;if(!reader.fetch(pc,o)){fault=true;fault_pc=pc;return false;}
  uint16_t n=pc+1;unsigned k=5,lo=o&15,v=0; auto incx=[&](int i){x=(x&0xf00)|((x+i)&255);};
  if(o==0xf50){z=c=I=false;k=7;}
  else if(o==0xf48){I=true;k=7;}
  else if(o==0xff8){halted=true;max_active=std::max(max_active,cycles-lastwake);publish();}
  else if(o==0xfdf){n=pop();k=7;}
  else if(o==0xfe0)sp=(sp&15)|(a<<4);
  else if(o==0xff0)sp=(sp&240)|a;
  else if((o&0xff0)==0xe00)a=lo;
  else if((o&0xff0)==0xe10)b=lo;
  else if((o&0xff0)==0xe20)write(x,lo);
  else if(o==0xe80)x=(x&255)|(a<<8);
  else if((o>>8)==0xb)x=(x&0xf00)|(o&255);
  else if((o>>8)==9){write(x,lo);write((x&0xf00)|((x+1)&255),(o>>4)&15);incx(2);}
  else if((o&0xff0)==0xe60){write(x,lo);incx(1);}
  else if(o==0xe90)y=(y&255)|(a<<8);
  else if((o>>8)==8)y=(y&0xf00)|(o&255);
  else if(o==0xad3){a|=read(y);z=a==0;k=7;}
  else if((o&0xff0)==0xc10){v=b+lo;b=v&15;z=b==0;c=v>15;k=7;}
  else if(o==0xec3)a=read(y);
  else if(o==0xec2)a=read(x);
  else if(o==0xec4)b=a;
  else if(o==0xec1)a=b;
  else if(o==0xec9)write(x,b);
  else if(o==0xec8)write(x,a);
  else if(o==0xea8)a=x&15;
  else if(o==0xe88)x=(x&0xff0)|a;
  else if(o==0xe89)x=(x&0xff0)|b;
  else if(o==0xf5e){c=false;k=7;}
  else if(o==0xe8c){bool cc=a&1;a=(a>>1)|(unsigned(c)<<3);c=cc;}
  else if((o&0xff0)==0xd00){a^=lo;z=a==0;k=7;}
  else if(o==0xeeb){write(x,read(y));incx(1);}
  else if(o==0xee8){write(x,a);incx(1);}
  else if(o==0xee0)incx(1);
  else if((o&0xff0)==0xfa0)a=read(lo);
  else if((o&0xff0)==0xfb0)b=read(lo);
  else if((o&0xff0)==0xf80)write(lo,a);
  else if((o&0xfe0)==0xdc0){v=o<0xdd0?a:b;z=v==lo;c=v<lo;k=7;}
  else if(o==0xf01){z=a==b;c=a<b;k=7;}
  else if((o&0xff0)==0xc00||o==0xa81||(o&0xff0)==0xc40){v=a+(o==0xa81?b:lo)+((o&0xff0)==0xc40?unsigned(c):0);a=v&15;c=v>15;z=a==0;k=7;}
  else if(o==0xa91){v=a+b+unsigned(c);a=v&15;c=v>15;z=a==0;k=7;}
  else if((o&0xff0)==0xc80){a&=lo;z=a==0;k=7;}
  else if((o&0xfe0)==0xe40)paging.pset(pc,o);
  else if((o>>8)==4){push(n);n=paging.call(pc,o&255);k=7;}
  else if((o>>8)==0||(o>>8)==2||(o>>8)==3||(o>>8)==6||(o>>8)==7){unsigned h=o>>8;if(h==0||(h==2&&c)||(h==3&&!c)||(h==6&&z)||(h==7&&!z))n=paging.jump(o&255);}
  else if(o==0xffb||o==0xfff)k=o==0xffb?5:7;
  else{fault=true;fault_pc=pc;fault_opcode=o;return false;}
  if(n>=32768){fault=true;fault_pc=pc;fault_opcode=o;return false;}
  pc=n;cycles+=k;defer=(o&0xfe0)==0xe40||o==0xf48;if((o&0xfe0)!=0xe40)paging.complete(pc);return !fault;
 }
 // Nonblocking host service: caller retains an absolute virtual-cycle target.
 // Instruction completion may overshoot target by <=19 cycles (incl. IRQ entry).
 // No gameplay, asset decoding or animation decisions on the host.
 size_t run_until(uint64_t target,size_t instruction_limit){size_t count=0;while(cycles<target&&count<instruction_limit&&!fault){if(!step(target))break;++count;}return count;}
 bool run_to_halt(){for(unsigned i=0;i<25000;++i){if(!step())return false;if(halted)return true;}return false;}
};
}
