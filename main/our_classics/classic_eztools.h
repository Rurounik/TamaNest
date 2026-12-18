/* R22 development: explicit ROM whitelist, only confirmed native memory layouts.
 * All accesses on the guest CPU owner task. No clocks, stage, saves or ROM edits. */
#ifndef CLASSIC_EZTOOLS_H
#define CLASSIC_EZTOOLS_H
#include "epson6200.h"
#include "santa_policy.h"
enum {CL_EZ_NONE,CL_EZ_CARE,CL_EZ_GROW};
enum {CL_EZ_P1=1,CL_EZ_ANGEL,CL_EZ_DM,CL_EZ_GM,CL_EZ_MORINO,CL_EZ_UMINO,CL_EZ_YAS,CL_EZ_TAMAOTCH,CL_EZ_SANTA};
typedef struct {uint32_t crc,size;uint8_t family,happy_max;} cl_ez_profile;
static const cl_ez_profile cl_ez_profiles[]={
 {0x5c864cb1u,12288,CL_EZ_P1,15},{0x15647a14u,12288,CL_EZ_P1,15},
 {0x9f97539eu,12288,CL_EZ_P1,15},{0x87bcb59fu,16384,CL_EZ_ANGEL,15},
 {0xbd56e590u,16384,CL_EZ_DM,4},{0x19a9e54eu,32768,CL_EZ_DM,4},
 {0x3000cf30u,32768,CL_EZ_DM,4},{0x27df4fd6u,32768,CL_EZ_DM,4},
 {0xbbf6b4feu,16384,CL_EZ_GM,4},{0x85e4bee9u,16384,CL_EZ_GM,4},
 {0x647ea772u,16384,CL_EZ_MORINO,15},
 {0xbaae4199u,16384,CL_EZ_UMINO,4},
 {0x0549477au,16384,CL_EZ_YAS,4},
 {0xa491fb55u,16384,CL_EZ_TAMAOTCH,4},
 {TN_SANTA_CRC,TN_SANTA_BYTES,CL_EZ_SANTA,4}
};
static inline const cl_ez_profile *cl_ez_find(uint32_t crc,uint32_t size){
 for(unsigned i=0;i<sizeof cl_ez_profiles/sizeof cl_ez_profiles[0];i++)
  if(cl_ez_profiles[i].crc==crc&&cl_ez_profiles[i].size==size)return &cl_ez_profiles[i];
 return 0;
}
static inline bool cl_ez_apply(ep_state *s,const cl_ez_profile *p,unsigned cmd){
 if(!p||s->illegal||s->keys)return false;
 uint8_t *r=s->ram;
 /* Santa R53 has item-driven transformations, not timed growth.
  * CARE fills the two guest heart fields only. Never change tier,
  * stock, transformation items, season/date, departure or RNG. */
 if(p->family==CL_EZ_SANTA){
  if(cmd!=CL_EZ_CARE||!tn_santa_safe(s)||r[5]||r[4]||r[2]!=11||
     r[18]||r[23]||r[25]||!r[0x69]||r[0x66]||r[0x67]||r[0x6c]||
     r[0xa2]||r[0xb9]||r[8]>4||r[9]>4)return false;
  r[8]=4;r[9]=4;return true;
 }
 /* R32 TamaOtch (A491FB55): 1DC/1DD is the native remaining
  * growth-hours countdown; 1EA/1EB is a different hourly timer.
  * The original ROM decrements growth at the hour boundary. Setting
  * one (not zero) arms the next native hour; never change RTC or the
  * hour tick, character, training or eligibility fields.
  * ROM dispatch 0A10: 1..5,11,12 have next-form paths; 7 and 14
  * have complementary conditional special paths; 6,8,9,10,13
  * must not expire their terminal timers. The ROM rechecks conditions
  * itself at expiry. */
 if(p->family==CL_EZ_TAMAOTCH){
  if(r[0x120]!=4||r[0x121]||r[0x122]!=4||
     r[0x123]!=1||r[0x124]||r[0x125]||r[0x127]||r[0x12b]||
     r[0x1e0]>4||r[0x1e1]>4)return false;
  if(cmd==CL_EZ_CARE){r[0x1e0]=4;r[0x1e1]=4;return true;}
  if(cmd!=CL_EZ_GROW)return false;
  unsigned ch=r[0x1d8];
  if(!((ch>=1&&ch<=5)||ch==11||ch==12||
       (ch==7&&r[0x1f7]<3)||(ch==14&&r[0x1f7]>=3&&r[0x1f7]<=15)))return false;
  if(r[0x1dc]>15||r[0x1dd]>15)return false;
  unsigned remaining=r[0x1dc]+16u*r[0x1dd];
  if(remaining<=1||remaining==255)return false;
  r[0x1dc]=1;r[0x1dd]=0;return true;
 }
 /* Yasashii: native room mode is 2 (not 0 as in GM/DM).
  * Stage elapsed minutes/hours at 48..4B, limit at 4C..4F.
  * Only the four ordinary pre-adult slots are enabled for GROW.
  * Adult/secret transformations are not enabled without a verified
  * qualification guard. CARE changes only the two native heart values. */
 if(p->family==CL_EZ_YAS){
  if(r[4]||r[8]||r[9]!=2||r[10]||!r[11]||r[11]>10||
     r[0x2b]!=15||r[0x2c]!=2||r[0x2d]!=1)return false;
  if(r[0x31]>4||r[0x32]>4)return false;
  if(cmd==CL_EZ_CARE){r[0x31]=4;r[0x32]=4;return true;}
  if(cmd!=CL_EZ_GROW||r[11]>4||r[12])return false;
  if(r[0x48]>9||r[0x49]>5||r[0x4c]>9||r[0x4d]>5)return false;
  unsigned limit=60u*(r[0x4e]+16u*r[0x4f])+r[0x4c]+10u*r[0x4d];
  unsigned elapsed=60u*(r[0x4a]+16u*r[0x4b])+r[0x48]+10u*r[0x49];
  if(!limit||elapsed>=limit-1)return false;
  unsigned prev=limit-1,min=prev%60,hour=prev/60;
  r[0x48]=min%10;r[0x49]=min/10;r[0x4a]=hour&15;r[0x4b]=hour>>4;
  return true;
 }

 /* Umino (CRC BAAE4199): 138/139 = elapsed baby minutes (BCD),
  * 162/163 = remaining growth hours (binary nibbles, awake only).
  * ROM checks zero at 0ba4 and selects the next form via 1d80 table.
  * Species 5 has the native conditional special evolution; other adults
  * and the final special form are not eligible. Never write species,
  * weight, clock, care criteria or event flags for GROW. */
 if(p->family==CL_EZ_UMINO){
  unsigned species=r[0x27];
  if(r[0x1a]!=3||r[0x20]!=2||r[0x72]!=15||r[0x73]||r[0x13a]||
     r[0x125]||species>9||r[0xc6]!=species||
     r[0x25]!=(species==0?1:4))return false;
  if(cmd==CL_EZ_CARE){if(r[0x7e]>4||r[0x7f]>4)return false;r[0x7e]=4;r[0x7f]=4;return true;}
  if(cmd!=CL_EZ_GROW||r[0x70])return false;
  if(species==0){
   if(r[0x138]>9||r[0x139]>9||10u*r[0x139]+r[0x138]>=55u)return false;
   r[0x138]=5;r[0x139]=5;return true;
  }
  if(species!=1&&species!=2&&species!=3&&species!=5)return false;
  if(r[0x162]>15||r[0x163]>15||!(r[0x162]|r[0x163]))return false;
  r[0x162]=0;r[0x163]=0;return true;
 }

 if(p->family==CL_EZ_P1||p->family==CL_EZ_ANGEL||p->family==CL_EZ_MORINO){
  if(r[0x3c]!=15||!r[0x5d]||r[0x5d]>15||r[0x2c]||(r[0x2d]&7)||(r[0x4a]&8)||(r[0x48]&8))return false;
  if(cmd==CL_EZ_CARE){r[0x40]=15;r[0x41]=15;return true;}
  /* Morino larva advances the native growth interval counter on
   * each expiration; the ROM reloads 12h until the cocoon starts.
   * Cocoon slot 13 has its own duration in the same countdown.
   * Do not touch the interval count, food, weight or temperature. */
  if(cmd==CL_EZ_GROW&&(p->family==CL_EZ_MORINO?
       (r[0x5d]==1||r[0x5d]==2||r[0x5d]==13):r[0x5d]<=3)){
   unsigned remaining=r[0x210]+16u*r[0x211]+256u*r[0x212];
   if(remaining<=1||remaining==4095)return false;
   r[0x210]=1;r[0x211]=0;r[0x212]=0;return true;
  }
  return false;
 }
 if(r[9]||r[10]||!r[11]||r[11]>15)return false;
 if(cmd==CL_EZ_CARE){r[0x3e]=4;if(r[0x3d]<p->happy_max)r[0x3d]=p->happy_max;return true;}
 if(cmd!=CL_EZ_GROW)return false;
 /* Digimon: slots 1/2 babies, 3/4 children, 5..11 adults,
  * 12..14 Perfect, 15 dead. The same stage timer drives all stages.
  * Do not expire an adult's lifespan unless its native Perfect
  * qualification flag is already set. Expiring an unqualified adult
  * can mark lifespan-over instead of evolving. Never set that flag,
  * battle counts, win score, RNG or species here. */
 if(p->family==CL_EZ_DM){
  if(r[11]>=12||(r[0x76]&2))return false;
  if(r[11]>=5&&!(r[0x76]&1))return false;
 }else if(r[11]>3)return false;
 if(p->family==CL_EZ_GM&&r[12])return false;
 if(r[0x48]>9||r[0x49]>5||r[0x4c]>9||r[0x4d]>5)return false;
 unsigned limit=60u*(r[0x4e]+16u*r[0x4f])+r[0x4c]+10u*r[0x4d];
 unsigned elapsed=60u*(r[0x4a]+16u*r[0x4b])+r[0x48]+10u*r[0x49];
 if(!limit||elapsed>=limit-1)return false;
 unsigned prev=limit-1,min=prev%60,hour=prev/60;
 r[0x48]=min%10;r[0x49]=min/10;r[0x4a]=hour&15;r[0x4b]=hour>>4;
 return true;
}
/* R33: a Morino larval stage contains four native timer intervals.
 * Follow only the next reloaded interval; never manufacture a stage/counter.
 * The caller owns the bounded lifetime and cancels on guest input. */
static inline void cl_ez_morino_follow(ep_state *s,const cl_ez_profile *p,uint8_t *interval){
 if(!*interval)return;
 if(!p||p->family!=CL_EZ_MORINO||s->illegal||s->ram[0x5d]!=2){*interval=0;return;}
 unsigned next=s->ram[0x50];
 if(next==*interval)return;
 if(next!=(unsigned)*interval+1u||next>4){*interval=0;return;}
 if(cl_ez_apply(s,p,CL_EZ_GROW))*interval=(uint8_t)next;
}
#endif
