/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "tn4u_idle.h"
#include <string.h>
#ifdef TN4U_HOST_SCAN
#define UNKNOWN UINT32_MAX
/* Known reset/return pairs already used by upstream CARE/AWAY tables. The
 * 4U+ main entry is documented in CiRIP/tama-4u-decomp (2409C76).
 * Resolve the other revision's main from the reset routine, not guessed RAM. */
static uint32_t direct_call(tn4u_code_read rd,void *ctx,uint32_t ret){
 uint32_t result=0;
 for(unsigned delay=0;delay<=1;delay++){
  uint32_t pc=ret-2-2*delay;uint16_t w=rd(ctx,pc);
  if((w&0xfe00)!=0x1c00||((w>>8)&1)!=delay)continue;
  uint16_t x=rd(ctx,pc-2),y=rd(ctx,pc-4);uint32_t off;
  if((x>>13)!=6)off=(uint32_t)(int32_t)(int8_t)w*2u;
  else if((y>>13)!=6){int32_t a=x&0x1fff;if(a&0x1000)a-=0x2000;off=(uint32_t)(a*512)|((w&255u)<<1);}
  else off=((uint32_t)(y&0x1ff8)<<19)|((uint32_t)(x&0x1fff)<<9)|((w&255u)<<1);
  uint32_t t=pc+off;if(t>=0x02408000u&&t<0x02410000u){if(result&&result!=t)return 0;result=t;}
 }
 return result;
}
typedef struct {uint16_t a;uint8_t width;uint32_t val;} store;
/* Static constant-address analysis, deliberately not an emulator. Collect
 * stores with explicit A0RAM addresses; unknown registers do not qualify. */
static unsigned stores(tn4u_code_read rd,void *ctx,uint32_t start,uint32_t end,store *out,unsigned cap){
 uint32_t reg[16],ext[2];unsigned ne=0,n=0;for(unsigned i=0;i<16;i++)reg[i]=UNKNOWN;
 for(uint32_t pc=start;pc<end;pc+=2){
  uint16_t w=rd(ctx,pc);unsigned c=w>>13,d=w&15,s=(w>>4)&15,o=(w>>10)&7,k=(w>>8)&3;
  if(c==6){if(ne==2){ne=0;continue;}ext[ne++]=w&0x1fff;continue;}
  uint32_t ex=ne==1?ext[0]:ne==2?(ext[0]<<13)|ext[1]:0;
  if(c==3){uint32_t im=(w>>4)&63;if(ne)im=ne==1?(ext[0]<<6)|im:(ext[0]<<19)|(ext[1]<<6)|im;
   if(o==3){if(!ne&&(im&32))im|=~63u;else if(ne==1&&(im&0x40000))im|=~0x7ffffu;reg[d]=im;}
   else if(o==0||o==1){if(reg[d]!=UNKNOWN)reg[d]=o==0?reg[d]+im:reg[d]-im;}else if(o!=2)reg[d]=UNKNOWN;
  }else if(c==1&&k<2){
   uint32_t a=reg[s];if(a!=UNKNOWN)a+=ex;
   if(o>=5&&a>=0x1000&&a<0x4f00&&n<cap)out[n++]=(store){(uint16_t)a,(uint8_t)(1u<<(o-5)),reg[d]};
   if(o<5)reg[d]=UNKNOWN;
   if(k==1)reg[s]=UNKNOWN;
  }else if(c==1&&k==2&&o==3&&!ne)reg[d]=reg[s];
  else if(c==0){/* Calls/branches may clobber state; do not propagate through them. */
   if(((w>>9)&15)>=4||((w>>9)&15)==3)for(unsigned i=0;i<16;i++)reg[i]=UNKNOWN;
   else if(w!=0)reg[d]=UNKNOWN;
  }else if(c==2){if(o<5)reg[d]=UNKNOWN;}
  else if(c!=4||o>=2)reg[d]=UNKNOWN;
  ne=0;
 }
 return n;
}
bool tn4u_room_find(tn4u_room *out,tn4u_code_read rd,void *ctx,uint32_t reset){
 *out=(tn4u_room){0};if(!rd)return false;
 uint32_t main=0;bool plus=reset==0x024f6256u;
 if(plus)main=0x02409c76u;
 else if(reset==0x024c680au)main=direct_call(rd,ctx,0x024c68c4u);
 if(!main)return false;
 /* Initialization sequence (4U+ sys_main): byte marker=0; ui_main_icon=0;
  * ui_icon_drawn=0; room_view=0; backlight=4. Require the layout relationships,
  * then independently identify room_idle by repeated writes in main.
  * No address is accepted just because a byte in RAM happens to be 0 or 1. */
 store a[256];unsigned n=stores(rd,ctx,main,main+0x1000,a,256);tn4u_room found={0};
 for(unsigned i=0;i+4<n;i++){
  store m=a[i],icon=a[i+1],drawn=a[i+2],view=a[i+3],back=a[i+4];
  if(m.width!=1||icon.width!=2||drawn.width!=2||view.width!=1||back.width!=1)continue;
  if((m.val!=UNKNOWN&&m.val!=0)||(icon.val!=UNKNOWN&&icon.val!=0)||(drawn.val!=UNKNOWN&&drawn.val!=0)||(view.val!=UNKNOWN&&view.val!=0)||(back.val!=UNKNOWN&&back.val!=4))continue;
  if((plus&&m.a!=0x3ff7)||m.a!=drawn.a+15||view.a!=icon.a+2||drawn.a<icon.a+12||drawn.a>icon.a+20)continue;
  if(back.a+1!=icon.a-1&&back.a+1!=icon.a-2)continue;
  tn4u_room p={(uint16_t)(back.a+1),view.a,icon.a,(uint16_t)(back.a-1),(uint16_t)(back.a-2)};
  if(found.idle&&memcmp(&found,&p,sizeof p))return false;
  found=p;
 }
 /* 4U+ BSS layout anchored at named D_0003FF7 in room_main.c. The
  * contiguous fields precede ui_icon_drawn (3fe8). Require actual stores
  * to these locations in the ROM before accepting this alternate layout.
  * This also handles reordered compiler stores in the prologue. */
 if(!found.idle && plus){
  tn4u_room candidate={0x3fd8,0x3fdc,0x3fda,0x3fd6,0x3fd5};
  unsigned seen=0; unsigned idlezero=0,idleone=0;
  for(uint32_t off=0;off<0x2700;off+=0x400){n=stores(rd,ctx,main+off,main+off+0x400,a,256);for(unsigned j=0;j<n;j++){
   store v=a[j];if(v.a==candidate.idle&&v.width==1){seen|=1;idlezero+=v.val==0;idleone+=v.val==1;}
   if(v.a==candidate.view&&v.width==1)seen|=2;
   if(v.a==candidate.icon&&v.width==2)seen|=4;
   if(v.a==0x3ff7&&v.width==1)seen|=8;
  }}
  if(seen==15&&idlezero&&idleone)found=candidate;
 }
 if(!found.idle)return false;
 /* Menus write room_idle=0; main restart writes it again. Require multiple
  * actual references to that store address beyond the initializer. */
 unsigned hits=0,zero=0,one=0;
 for(uint32_t off=0;off<0x2700;off+=0x400){n=stores(rd,ctx,main+off,main+off+0x400,a,256);for(unsigned j=0;j<n;j++)if(a[j].width==1&&a[j].a==found.idle){hits++;zero+=a[j].val==0;one+=a[j].val==1;}}
 if(hits<3||!zero||!one)return false;
 *out=found;return true;
}
#endif
bool tn4u_room_idle(const tn4u_room *p,const uint8_t *ram,size_t n){
 if(!p||!ram||!p->idle||!p->view||!p->icon||!p->comm||!p->notice||p->idle>=n||p->view>=n||(size_t)p->icon+1>=n||p->comm>=n||p->notice>=n)return false;
 return ram[p->idle]==1&&ram[p->view]==0&&!ram[p->icon]&&!ram[p->icon+1]&&!ram[p->comm]&&!ram[p->notice];
}

#ifdef TN4U_HOST_SCAN
/* Decode S1C33 relative CALL, including EXT and the optional delay slot.
 * Match a native call to the content browser by its two calls to the same
 * entry-count helper (first -1, then 0) and the reader's subsequent save.
 * These are source-backed structural anchors in the 4U+ decompilation;
 * only an unambiguous match permits an APK success notification. */
static uint32_t call_target(tn4u_code_read rd,void *ctx,uint32_t pc,uint32_t *ret){
 uint16_t w=rd(ctx,pc);if((w&0xfe00u)!=0x1c00u)return 0;
 uint16_t x=rd(ctx,pc-2),y=rd(ctx,pc-4);uint32_t off;
 if((x>>13)!=6)off=(uint32_t)(int32_t)(int8_t)w*2u;
 else if((y>>13)!=6){int32_t z=x&0x1fff;if(z&0x1000)z-=0x2000;off=((uint32_t)z<<9)|((w&255u)<<1);}
 else off=((uint32_t)(y&0x1ff8)<<19)|((uint32_t)(x&0x1fff)<<9)|((w&255u)<<1);
 *ret=pc+2+((w&0x100)?2:0);return pc+off;
}
static bool arg_near(tn4u_code_read rd,void *ctx,uint32_t pc,unsigned v){
 uint16_t ins=(uint16_t)(0x6c06u|((v&63u)<<4));
 for(int k=-4;k<=1;k++)if(rd(ctx,pc+(uint32_t)(2*k))==ins)return true;
 return false;
}
static bool browser_prologue(tn4u_code_read rd,void *ctx,uint32_t t){
 for(uint32_t a=t;a<t+0xa0;a+=2){uint32_t ignored;uint32_t helper=call_target(rd,ctx,a,&ignored);
  if(helper<0x02516e3au||helper>=t||!arg_near(rd,ctx,a,63))continue;
  for(uint32_t b=a+2;b<a+0x30;b+=2)if(call_target(rd,ctx,b,&ignored)==helper&&arg_near(rd,ctx,b,0))return true;
 }return false;
}
uint32_t tn4u_browser_return(tn4u_code_read rd,void *ctx,uint32_t reset){
 if(!rd||reset!=0x024f6256u)return 0;
 uint32_t result=0;
 for(uint32_t pc=0x02514854u;pc<0x0251674au;pc+=2){uint32_t ret=0,t=call_target(rd,ctx,pc,&ret);
  if(t<0x02516e3au||t>=0x02518658u||!browser_prologue(rd,ctx,t))continue;
  bool save=false;for(uint32_t a=ret;a<ret+0x70&&a<0x0251674au;a+=2){uint32_t r;if(call_target(rd,ctx,a,&r)==0x0250bf80u){save=true;break;}}
  if(!save)continue;
  if(result&&result!=ret)return 0;
  result=ret;
 }return result;
}
#endif
bool tn4u_browser_active(uint32_t ret,const uint8_t *ram,size_t n,uint32_t sp){
 if(!ret||!ram||n<0x5000u||sp<0x1000u||sp>=0x4ffcu||(sp&3u))return false;
 for(uint32_t a=sp;a<0x4ffcu;a+=4){uint32_t v=ram[a]|((uint32_t)ram[a+1]<<8)|((uint32_t)ram[a+2]<<16)|((uint32_t)ram[a+3]<<24);if(v==ret)return true;}
 return false;
}

/* R07 verified against 4U Plus En.bin. 25140B8 call.d spot_reader(1)
 * returns to 25140BC; 24F74A0 call.d session menu(6) returns to 24F74A4,
 * menu selector 6 stores session type 8 at 4377. These stack anchors are
 * unique to the two native entry points. */
bool tn4u_room_r07(const tn4u_room *p,uint32_t browser){
 return p&&p->idle==0x142e&&p->view==0x3fd4&&p->icon==0x3fd2&&p->comm==0xe84&&p->notice==0xdf7&&browser==0x251651e;
}
unsigned tn4u_native_mode_r07(const uint8_t *ram,size_t n,uint32_t sp){
 if(!ram||n<0x5000||!ram[0xe84]||ram[0x142e]||ram[0x1440])return 0;
 if(tn4u_browser_active(0x25140bcu,ram,n,sp))return 2;
 if(ram[0x4377]==8&&tn4u_browser_active(0x24f74a4u,ram,n,sp))return 1;
 return 0;
}
bool tn4u_room_r07_eligible(const uint8_t *ram,size_t n){
 /* nfc_may_arm: healthy, not egg, no sitter, display awake. The room
  * predicate also excludes selected icons, sub-screens and notices. */
 return ram&&n>=0x5000&&ram[0x11e2]!=0&&!ram[0x11ad]&&!ram[0x0e8c]&&!ram[0x1440];
}

/* R38: both native layouts are fingerprint-selected before the emu task. */
unsigned tn4u_native_mode(const tn4u_native_profile *p,const uint8_t *ram,size_t n,uint32_t sp){
 if(!p||!ram||n<0x5000||!ram[p->room.comm]||ram[p->room.idle]||ram[p->display])return 0;
 if(tn4u_browser_active(p->spot_return,ram,n,sp))return 2;
 if(ram[p->session]==8&&tn4u_browser_active(p->app_return,ram,n,sp))return 1;
 return 0;
}
bool tn4u_native_eligible(const tn4u_native_profile *p,const uint8_t *ram,size_t n){
 return p&&ram&&n>=0x5000&&ram[p->stage]!=0&&!ram[p->sick]&&!ram[p->sitter]&&!ram[p->display];
}
uint32_t tn4u_native_bump_count(const tn4u_native_profile *p,const uint8_t *ram,size_t n){
 if(!p||!ram||n<0x5000)return 0;
 return (uint32_t)ram[p->bump_count]|((uint32_t)ram[p->bump_count+1]<<8);
}
