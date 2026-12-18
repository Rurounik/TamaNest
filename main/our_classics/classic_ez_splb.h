/* R24: Connection V3/Uratama, exact dump CRCs only.
 * RAM accessor starts at guest $0040. All writes happen on the CPU owner.
 * V3 hearts and points verified on native status; Ura hearts verified on
 * native status, money verified by ROM BCD add/subtract/saturation routines.
 * R31: growth uses native elapsed hour/minute fields, never RTC or stage. */
#ifndef TN_CLASSIC_EZ_SPLB_H
#define TN_CLASSIC_EZ_SPLB_H
#include <stdbool.h>
#include <stdint.h>
enum {CX_EZ_CARE=1,CX_EZ_READ_POINTS,CX_EZ_WRITE_POINTS,CX_EZ_GROW};
typedef struct {
 uint32_t crc,max_points;
 uint16_t happy,hunger,points;
 uint8_t stage,state,menu,menu_sub,npoints;
 uint16_t grow_min,grow_hours,grow_limit;
 uint8_t grow_caps[4];
} cx_ez_profile;
static const cx_ez_profile cx_ez_profiles[]={
 {0x301f0e87u,9999u,0xa1,0xa2,0x154,0xcf,0x6c,0x70,0x71,2,0xac,0x14b,0xb2,{1,24,72,168}},
 {0xce2dbaf4u,99999u,0xa0,0xa1,0x157,0xcf,0x6b,0x6f,0x70,3,0xab,0x14e,0xb1,{1,48,72,240}}
};
static inline const cx_ez_profile *cx_ez_find(uint32_t crc,uint32_t size){
 if(size!=524288u)return 0;
 for(unsigned i=0;i<sizeof(cx_ez_profiles)/sizeof(cx_ez_profiles[0]);++i)
  if(cx_ez_profiles[i].crc==crc)return &cx_ez_profiles[i];
 return 0;
}
static inline bool cx_ez_apply(uint8_t *ram,const cx_ez_profile *p,unsigned cmd,uint32_t *value){
 if(!ram||!p||!value)return false;
 #define CX_EZ_RAM(a) ram[(a)-0x40u]
 unsigned stage=CX_EZ_RAM(p->stage),state=CX_EZ_RAM(p->state);
 if(!stage||stage>5u||(state&6u)||CX_EZ_RAM(p->menu)||CX_EZ_RAM(p->menu_sub))return false;
 /* R35: Uratama native heart counters saturate at 6; V3 stays at 4. */
 unsigned heart_max=p->crc==0xce2dbaf4u?6u:4u;
 if(CX_EZ_RAM(p->happy)>heart_max||CX_EZ_RAM(p->hunger)>heart_max)return false;
 if(cmd==CX_EZ_CARE){CX_EZ_RAM(p->happy)=heart_max;CX_EZ_RAM(p->hunger)=heart_max;return true;}
 /* CF is the native life stage; 85/84 were RTC hour fields in R24.
  * Native timer advances once per guest minute; do not touch RTC seconds.
  * Stage limits are read from the guest; only the observed normal limits
  * for this exact ROM are allowed. Never expire the senior lifespan.
  * Menu, school/event, asleep, sick and dead states are blocked. */
 if(cmd==CX_EZ_GROW){
  if(stage>4u||(state&7u))return false;
  unsigned m0=CX_EZ_RAM(p->grow_min),m1=CX_EZ_RAM(p->grow_min+1);
  unsigned h0=CX_EZ_RAM(p->grow_hours),h1=CX_EZ_RAM(p->grow_hours+1);
  unsigned l0=CX_EZ_RAM(p->grow_limit),l1=CX_EZ_RAM(p->grow_limit+1);
  if(m0>9||m1>5||h0>15||h1>15||l0>15||l1>15)return false;
  unsigned limit=l0+16u*l1,hours=h0+16u*h1;
  if(limit!=p->grow_caps[stage-1]||!limit||hours>=limit)return false;
  if(hours==limit-1u&&m0==9&&m1==5)return false;
  unsigned prev=limit-1u;
  CX_EZ_RAM(p->grow_hours)=prev&15u;
  CX_EZ_RAM(p->grow_hours+1)=prev>>4;
  CX_EZ_RAM(p->grow_min)=9;
  CX_EZ_RAM(p->grow_min+1)=5;
  return true;
 }
 unsigned v=0,mul=1;
 for(unsigned i=0;i<p->npoints;++i){
  unsigned b=CX_EZ_RAM(p->points+i),lo=b&15u,hi=b>>4;
  if(lo>9||hi>9)return false;
  v+=mul*(lo+10u*hi);mul*=100u;
 }
 if(v>p->max_points)return false;
 if(cmd==CX_EZ_READ_POINTS){*value=v;return true;}
 if(cmd!=CX_EZ_WRITE_POINTS||*value>p->max_points)return false;
 v=*value;
 for(unsigned i=0;i<p->npoints;++i){CX_EZ_RAM(p->points+i)=(uint8_t)(v%10u|((v/10u%10u)<<4));v/=100u;}
 #undef CX_EZ_RAM
 return true;
}
/* R33: wait out the specific native C-hold room animation on Uratama.
 * Never clear menu/substate flags and never broaden cx_ez_apply's guards. */
static inline bool cx_ez_ura_wait(const uint8_t *ram,const cx_ez_profile *p){
 return ram&&p&&p->crc==0xce2dbaf4u&&ram[p->stage-0x40]>=1&&ram[p->stage-0x40]<=5&&
        (ram[p->state-0x40]==0||ram[p->state-0x40]==8)&&ram[p->menu-0x40]==0&&ram[p->menu_sub-0x40]==0x0d;
}
/* T7 profiles share the existing menu's max_points field only. */
static const cx_ez_profile cx_ez_t7_profiles[]={
 {0x57401bedu,999999999u,0x326,0x327,0x320,0,0,0,0,5,0,0,0,{0,0,0,0}},
 {0xe9b7ab38u,999999999u,0x326,0x327,0x320,0,0,0,0,5,0,0,0,{0,0,0,0}}
};
static inline const cx_ez_profile *cx_ez_t7_find(uint32_t crc,uint32_t size){
 if(crc==0x57401bedu&&size==655360u)return &cx_ez_t7_profiles[0];
 if(crc==0xe9b7ab38u&&size==786432u)return &cx_ez_t7_profiles[1];
 return 0;
}
typedef uint8_t (*cx_ez_t7_read)(uint16_t);
typedef void (*cx_ez_t7_write)(uint16_t,uint8_t);
static inline bool cx_ez_t7_apply(cx_ez_t7_read rd,cx_ez_t7_write wr,const cx_ez_profile *p,unsigned cmd,uint32_t *value){
 if(!rd||!wr||!p||!value)return false;
 bool friends=p->crc==0xe9b7ab38u;
 if(!friends&&p->crc!=0x57401bedu)return false;
 /* Native room or C-button close-up; other modes/substates stay blocked. */
 if(rd(0x22)!=2||rd(0x23)!=2||(rd(0x24)!=0&&rd(0x24)!=2))return false;
 unsigned ch=rd(0x310);
 if(!ch||ch>=(friends?47u:39u))return false;
 /* Friends ROM table E178: IDs 1-2 baby, 3-6 child, 7-12 teen,
  * 13-46 adult. TamaGO keeps the native stage in $311. */
 unsigned stage=friends?(ch<=2?1u:ch<=6?2u:ch<=12?3u:4u):rd(0x311);
 if(!stage||stage>5)return false;
 if(rd(0x326)>7||rd(0x327)>6)return false;
 if(cmd==CX_EZ_CARE){wr(0x326,7);wr(0x327,6);return true;}
 if(cmd==CX_EZ_GROW){
  if(stage>3)return false;
  /* Native event-pending bits; do not restart an already queued evolution. */
  if(rd(friends?0x314:0x315)&(friends?4u:16u))return false;
  unsigned haddr=friends?0x318:0x31c,maddr=haddr+1;
  unsigned h=rd(haddr),m=rd(maddr);
  if(m>=60)return false;
  /* Native timer is cumulative, not RTC. Baby native trigger is 1:03
   * on TamaGO; Friends uses 1:08 (1:03 may be missed in room).
   * Child/teen have random windows at 25/49h and
   * unconditional native eligibility after those hours. Arm just before
   * the unconditional window; do not modify RNG, stage or care criteria. */
  unsigned nh=stage==1?1:stage==2?25:49,nm=stage==1?(friends?7:2):59;
  if(h*60u+m>=nh*60u+nm)return false;
  wr(haddr,(uint8_t)nh);wr(maddr,(uint8_t)nm);return true;
 }
 uint32_t v=0,mul=1;
 for(unsigned i=0;i<5;i++){
  unsigned b=rd(0x320+i),lo=b&15u,hi=b>>4;
  if(lo>9||hi>9||(i==4&&hi))return false;
  v+=mul*(lo+10u*hi);if(i<4)mul*=100u;
 }
 if(cmd==CX_EZ_READ_POINTS){*value=v;return true;}
 if(cmd!=CX_EZ_WRITE_POINTS||*value>p->max_points)return false;
 v=*value;
 for(unsigned i=0;i<5;i++){wr(0x320+i,(uint8_t)(v%10u|((v/10u%10u)<<4)));v/=100u;}
 return true;
}
#endif
