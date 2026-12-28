#pragma once
/* Native experimental M37520 interpreter for Pocket Pikachu.
 * Instruction and peripheral model based on BrickEmuPy M37520.py (CC0-1.0).
 * https://github.com/azya52/BrickEmuPy ; no ROM modifications.
 * Master-clock timing follows the reference model, not hardware calibration. */
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#define PP_ROM_SIZE 20480u
#define PP_ROM_CRC 0x20c481e4u
#define PP_HZ 4000000u
#define PP_MAGIC 0x3150504du
#define PP_C 1u
#define PP_Z 2u
#define PP_I 4u
#define PP_D 8u
#define PP_B 16u
#define PP_T 32u
#define PP_V 64u
#define PP_N 128u
/* Clock units: master cycles * 512. 4MHz / 32768 = 62500/512. */
typedef struct {
 uint32_t magic; uint16_t pc; uint8_t a,x,y,sp,p,wait,stop,illegal,op,keys,reflect;
 uint8_t ram[512],lcd[176],io[64]; uint16_t t[5],latch[5];
 int64_t phase[5],credit; uint64_t clock,inst,edge; uint32_t hz; uint8_t last_pin;
} pp_state;
typedef struct { const uint8_t *rom; pp_state s; uint32_t key_reads; } pp_core;   /* (key_reads: TamaNest 2026-12-22, the game's reads of key port P2) */
static inline unsigned pp_lcd_base(pp_core *c){return c->s.io[0x39]&4?0x40:0x340;}
static inline uint8_t pp_port(pp_core *c,unsigned i){
 static const uint8_t ext[]={0,0,0,0x90,0x2b};uint8_t dir=c->s.io[i*2+1];
 uint8_t v=c->s.io[0xb+i]|ext[i];if(i==2)v&=(uint8_t)~c->s.keys;if(i==4&&c->s.reflect)v&=0xfe;
 return (dir&c->s.io[i*2])|(~dir&v);
}
static inline uint8_t pp_read(pp_core *c, uint16_t a)
{
    unsigned base = pp_lcd_base(c);
    if (a >= base && a < base + 176) {
        return c->s.lcd[a - base];
    }
    if (a >= 0x40 && a < 0x240) {
        return c->s.ram[a - 0x40];
    }
    if (a >= 0xb000) {
        return c->rom[a - 0xb000];
    }
    if (a >= 64) {
        return 0;
    }
    if (a < 10 && !(a & 1)) {
        if (a == 4) c->key_reads++;   /* (TamaNest 2026-12-22) */
        return pp_port(c, a / 2);
    }
    if (a >= 0x20 && a <= 0x23) {
        return (uint8_t)(c->s.t[(a - 0x20) / 2] >> ((a & 1) * 8));
    }
    if (a >= 0x24 && a <= 0x26) {
        return (uint8_t)c->s.t[a - 0x22];
    }
    return c->s.io[a];
}
static inline void pp_write(pp_core *c,uint16_t a,uint8_t v){unsigned base=pp_lcd_base(c);pp_state*s=&c->s;if(a>=base&&a<base+176){s->lcd[a-base]=v;return;}if(a>=0x40&&a<0x240){s->ram[a-0x40]=v;return;}if(a>=64)return;
 if(a==0x3c||a==0x3d){s->io[a]&=v;return;}
 if(a>=0x20&&a<=0x23){unsigned i=(a-0x20)/2,sh=(a&1)*8;s->latch[i]=(uint16_t)((s->t[i]&~(0xffu<<sh))|(v<<sh));if(i||!(s->io[0x27]&1))s->t[i]=s->latch[i];return;}
 if(a>=0x24&&a<=0x26){unsigned i=a-0x22;s->latch[i]=v;if(i!=3||!(s->io[0x29]&4))s->t[i]=v;return;}
 if(a==8||a==9)v&=0xfe;
 if(a==6){uint8_t pin=(v>>5)&3;if(pin!=s->last_pin){uint64_t d=s->clock-s->edge;if(s->edge&&d>=512*30u&&d<=512*40000u)s->hz=(uint32_t)((uint64_t)PP_HZ*256/d);else if(d>512*40000u)s->hz=0;s->last_pin=pin;s->edge=s->clock;}}
 s->io[a]=v;
}
static inline uint16_t pp_word(pp_core*c,uint16_t a){return pp_read(c,a)|(uint16_t)pp_read(c,(uint16_t)(a+1))<<8;}
static inline uint16_t pp_zword(pp_core*c,uint8_t a){return pp_read(c,a)|(uint16_t)pp_read(c,(uint8_t)(a+1))<<8;}
static inline uint8_t pp_fetch(pp_core*c){return pp_read(c,c->s.pc++);}
static inline uint16_t pp_fword(pp_core*c){uint8_t lo=pp_fetch(c);return lo|(uint16_t)pp_fetch(c)<<8;}
static inline void pp_flag(pp_core*c,unsigned bit,bool b){if(b)c->s.p|=bit;else c->s.p&=(uint8_t)~bit;}
static inline uint8_t pp_nz(pp_core*c,uint8_t v){pp_flag(c,PP_N,v&128);pp_flag(c,PP_Z,v==0);return v;}
static inline void pp_push(pp_core*c,uint8_t v){pp_write(c,((c->s.io[0x3b]&4)?0x100:0)|c->s.sp--,v);}
static inline uint8_t pp_pop(pp_core*c){return pp_read(c,((c->s.io[0x3b]&4)?0x100:0)|++c->s.sp);}
static inline void pp_call(pp_core*c,uint16_t a){pp_push(c,c->s.pc>>8);pp_push(c,(uint8_t)c->s.pc);c->s.pc=a;}
static inline void pp_return(pp_core*c){uint8_t lo=pp_pop(c);c->s.pc=lo|(uint16_t)pp_pop(c)<<8;}
static inline void pp_irq(pp_core*c,unsigned vector){c->s.wait=0;pp_push(c,c->s.pc>>8);pp_push(c,(uint8_t)c->s.pc);pp_push(c,c->s.p);c->s.p|=PP_I;c->s.pc=pp_word(c,(uint16_t)(0x10000u-vector));}
static inline void pp_init(pp_core*c,const uint8_t*r){memset(c,0,sizeof *c);c->rom=r;c->s.magic=PP_MAGIC;c->s.p=PP_I;c->s.io[0x3b]=0x4c;c->s.t[0]=c->s.latch[0]=65535;c->s.t[1]=c->s.latch[1]=65535;c->s.t[2]=c->s.latch[2]=255;c->s.t[3]=c->s.latch[3]=1;c->s.t[4]=c->s.latch[4]=255;c->s.pc=pp_word(c,0xfffc);}
static inline bool pp_state_valid(const pp_state*s){if(s->magic!=PP_MAGIC||s->pc<0xb000||s->illegal||s->wait>1||s->stop>1||s->reflect>1||s->last_pin>3||s->credit>0||s->credit< -4000000||s->edge>s->clock)return false;for(unsigned i=0;i<5;i++){if(s->phase[i]<-4000000||s->phase[i]>510000000LL||(i>=2&&(s->t[i]>255||s->latch[i]>255)))return false;}return true;}
static inline void pp_input(pp_core*c,uint8_t k,bool step){uint8_t p2=pp_port(c,2),p4=pp_port(c,4);c->s.keys=k;c->s.reflect=step;if(p2&~pp_port(c,2))c->s.io[0x3d]|=0x20;uint8_t new4=pp_port(c,4);if(((p4^new4)&1)&&!!(c->s.io[0x3a]&1)==!!(new4&1))c->s.io[0x3c]|=1;}
static inline void pp_cmp(pp_core*c,uint8_t a,uint8_t b){int n=a-b;pp_nz(c,(uint8_t)n);pp_flag(c,PP_C,n>=0);}
static inline unsigned pp_branch(pp_core*c,bool cond){int8_t off=(int8_t)pp_fetch(c);if(cond)c->s.pc=(uint16_t)(c->s.pc+off);return cond?4:2;}
static inline unsigned pp_exec(pp_core*c){pp_state*s=&c->s;uint8_t op=pp_fetch(c),v=0,b;uint16_t a=0;unsigned cyc=0,group=op>>5;int n;bool tf=s->p&PP_T; s->inst++;
 /* M740 bit instruction families: bit is encoded in bits 7..5. */
 switch(op&31){case 3:case 19:case 7:case 23:{bool zp=(op&7)==7;v=zp?pp_read(c,pp_fetch(c)):s->a;bool hit=(v&(1u<<group))!=0;int8_t d=(int8_t)pp_fetch(c);bool take=hit==!(op&16);if(take)s->pc=(uint16_t)(s->pc+d);return (zp?5:4)+(take?2:0);}case 11:case 27:case 15:case 31:{bool zp=(op&7)==7;if(zp){a=pp_fetch(c);v=pp_read(c,a);}else v=s->a;if(op&16)v&=(uint8_t)~(1u<<group);else v|=1u<<group;if(zp)pp_write(c,a,v);else s->a=v;return zp?5:2;}default:break;}
 /* ORA AND EOR ADC STA LDA CMP SBC common addressing. */
 if((op&3)==1&&op!=0x89){switch(op&31){case 1:a=pp_zword(c,(uint8_t)(pp_fetch(c)+s->x));cyc=6;break;case 5:a=pp_fetch(c);cyc=3;break;case 9:v=pp_fetch(c);cyc=2;break;case 13:a=pp_fword(c);cyc=4;break;case 17:a=(uint16_t)(pp_zword(c,pp_fetch(c))+s->y);cyc=6;break;case 21:a=(uint8_t)(pp_fetch(c)+s->x);cyc=group==0?3:4;break;case 25:a=(uint16_t)(pp_fword(c)+s->y);cyc=5;break;case 29:a=(uint16_t)(pp_fword(c)+s->x);cyc=5;break;default:break;}
 if(group==4){pp_write(c,a,s->a);return (op==0x8d)?7:cyc+1;}if((op&31)!=9)v=pp_read(c,a);b=tf?pp_read(c,s->x):s->a;uint8_t r=0;switch(group){case 0:r=b|v;break;case 1:r=b&v;break;case 2:r=b^v;break;case 3:n=b+v+(s->p&PP_C);if((s->p&PP_D)&&((b&15)+(v&15)+(s->p&PP_C)>9))n+=6;pp_flag(c,PP_V,~(b^v)&(b^n)&128);if((s->p&PP_D)&&n>0x99)n+=0x60;pp_flag(c,PP_C,n>255);r=n;break;case 5:r=v;break;case 6:pp_cmp(c,b,v);return cyc+tf;case 7:n=b-v-!(s->p&PP_C);if(s->p&PP_D){if((b&15)-(v&15)-!(s->p&PP_C)<0)n-=6;if(n<0)n-=0x60;}pp_flag(c,PP_V,(b^v)&(b^n)&128);pp_flag(c,PP_C,n>=0);r=n;break;default:break;}pp_nz(c,r);if(tf){pp_write(c,s->x,r);cyc+=group==5?2:3;}else s->a=r;return cyc;}
 /* Shift/rotate and INC/DEC memory/accumulator. */
 if((op&3)==2&&(group<4||group>=6)&&((op&31)==6||(op&31)==14||(op&31)==22||(op&31)==30||((op&31)==10&&group<4))){bool acc=(op&31)==10;switch(op&31){case 6:a=pp_fetch(c);cyc=5;break;case 14:a=pp_fword(c);cyc=6;break;case 22:a=(uint8_t)(pp_fetch(c)+s->x);cyc=6;break;case 30:a=(uint16_t)(pp_fword(c)+s->x);cyc=7;break;default:cyc=2;break;}v=acc?s->a:pp_read(c,a);b=s->p&PP_C;switch(group){case 0:pp_flag(c,PP_C,v&128);v<<=1;break;case 1:pp_flag(c,PP_C,v&128);v=(v<<1)|b;break;case 2:pp_flag(c,PP_C,v&1);v>>=1;break;case 3:pp_flag(c,PP_C,v&1);v=(v>>1)|(b<<7);break;case 6:v--;break;case 7:v++;break;}pp_nz(c,v);if(acc)s->a=v;else pp_write(c,a,v);return cyc;}
 switch(op){
 case 0x00:s->pc++;s->p|=PP_B;pp_irq(c,34);return 7;
 case 0x02:a=pp_zword(c,pp_fetch(c));pp_call(c,a);return 7;
 case 0x20:a=pp_fword(c);pp_call(c,a);return 6;
 case 0x22:a=0xff00|pp_fetch(c);pp_call(c,a);return 5;
 case 0x40:s->p=pp_pop(c);pp_return(c);return 6;
 case 0x60:pp_return(c);return 6;
 case 0x4c:s->pc=pp_fword(c);return 3;
 case 0x6c:a=pp_fword(c);s->pc=pp_word(c,a);return 5;
 case 0xb2:s->pc=pp_zword(c,pp_fetch(c));return 4;
 case 0x08:pp_push(c,s->p);return 3;case 0x28:s->p=pp_pop(c);return 4;case 0x48:pp_push(c,s->a);return 3;case 0x68:s->a=pp_nz(c,pp_pop(c));return 4;
 case 0x10:return pp_branch(c,!(s->p&PP_N));case 0x30:return pp_branch(c,s->p&PP_N);case 0x50:return pp_branch(c,!(s->p&PP_V));case 0x70:return pp_branch(c,s->p&PP_V);case 0x90:return pp_branch(c,!(s->p&PP_C));case 0xb0:return pp_branch(c,s->p&PP_C);case 0xd0:return pp_branch(c,!(s->p&PP_Z));case 0xf0:return pp_branch(c,s->p&PP_Z);case 0x80:return pp_branch(c,true);
 case 0x12:s->p&=~PP_T;return 2;case 0x32:s->p|=PP_T;return 2;case 0x18:s->p&=~PP_C;return 2;case 0x38:s->p|=PP_C;return 2;case 0x58:s->p&=~PP_I;return 2;case 0x78:s->p|=PP_I;return 2;case 0xb8:s->p&=~PP_V;return 2;case 0xd8:s->p&=~PP_D;return 2;case 0xf8:s->p|=PP_D;return 2;
 case 0x24:case 0x2c:a=op==0x24?pp_fetch(c):pp_fword(c);v=pp_read(c,a);pp_flag(c,PP_N,v&128);pp_flag(c,PP_V,v&64);pp_flag(c,PP_Z,!(s->a&v));return op==0x24?3:4;
 case 0x3c:v=pp_fetch(c);pp_write(c,pp_fetch(c),v);return 4;case 0x44:a=pp_fetch(c);pp_write(c,a,pp_nz(c,~pp_read(c,a)));return 5;case 0x64:pp_nz(c,pp_read(c,pp_fetch(c)));return 3;case 0x82:a=pp_fetch(c);v=pp_read(c,a);pp_write(c,a,(v>>4)|(v<<4));return 8;
 case 0x62:a=(uint8_t)(pp_fetch(c)+s->x);n=s->a*pp_read(c,a);pp_push(c,n>>8);s->a=n;return 15;case 0xe2:a=(uint8_t)(pp_fetch(c)+s->x);n=pp_zword(c,a);if(s->a){pp_push(c,n%s->a);s->a=n/s->a;}return 16;
 case 0x42:s->stop=1;return 2;case 0xc2:s->wait=1;return 2;case 0xea:return 2;
 case 0x1a:s->a=pp_nz(c,s->a-1);return 2;case 0x3a:s->a=pp_nz(c,s->a+1);return 2;case 0x88:s->y=pp_nz(c,s->y-1);return 2;case 0xc8:s->y=pp_nz(c,s->y+1);return 2;case 0xca:s->x=pp_nz(c,s->x-1);return 2;case 0xe8:s->x=pp_nz(c,s->x+1);return 2;
 case 0xaa:s->x=pp_nz(c,s->a);return 2;case 0xa8:s->y=pp_nz(c,s->a);return 2;case 0x8a:s->a=pp_nz(c,s->x);return 2;case 0x98:s->a=pp_nz(c,s->y);return 2;case 0x9a:s->sp=s->x;return 2;case 0xba:s->x=pp_nz(c,s->sp);return 2;
 case 0xa0:s->y=pp_nz(c,pp_fetch(c));return 2;case 0xa2:s->x=pp_nz(c,pp_fetch(c));return 2;
 case 0xa4:case 0xa6:a=pp_fetch(c);cyc=3;break;case 0xac:case 0xae:a=pp_fword(c);cyc=4;break;case 0xb4:a=(uint8_t)(pp_fetch(c)+s->x);cyc=4;break;case 0xb6:a=(uint8_t)(pp_fetch(c)+s->y);cyc=4;break;case 0xbc:a=(uint16_t)(pp_fword(c)+s->x);cyc=5;break;case 0xbe:a=(uint16_t)(pp_fword(c)+s->y);cyc=5;break;
 case 0x84:pp_write(c,pp_fetch(c),s->y);return 4;case 0x86:pp_write(c,pp_fetch(c),s->x);return 4;case 0x8c:pp_write(c,pp_fword(c),s->y);return 5;case 0x8e:pp_write(c,pp_fword(c),s->x);return 5;case 0x94:a=(uint8_t)(pp_fetch(c)+s->x);pp_write(c,a,s->y);return 5;case 0x96:a=(uint8_t)(pp_fetch(c)+s->y);pp_write(c,a,s->x);return 5;
 case 0xc0:pp_cmp(c,s->y,pp_fetch(c));return 2;case 0xe0:pp_cmp(c,s->x,pp_fetch(c));return 2;case 0xc4:pp_cmp(c,s->y,pp_read(c,pp_fetch(c)));return 3;case 0xe4:pp_cmp(c,s->x,pp_read(c,pp_fetch(c)));return 3;case 0xcc:pp_cmp(c,s->y,pp_read(c,pp_fword(c)));return 4;case 0xec:pp_cmp(c,s->x,pp_read(c,pp_fword(c)));return 4;
 default:s->illegal=1;s->op=op;return 2;}
 if(op&2)s->x=pp_nz(c,pp_read(c,a));else s->y=pp_nz(c,pp_read(c,a));return cyc;
}
static inline uint64_t pp_div(pp_core*c){return (c->s.io[0x3b]&128)?125000u:(c->s.io[0x3b]&64)?4096u:1024u;}
static inline void pp_timer(pp_core*c,unsigned i,uint64_t dt,uint64_t period){pp_state*s=&c->s;if(!period)period=512;s->phase[i]-=(int64_t)dt;while(s->phase[i]<=0){s->phase[i]+=(int64_t)period;if(!s->t[i]){s->t[i]=s->latch[i];if(i==2)s->io[0x3d]|=16;else s->io[0x3c]|=(i==0?16:i==1?32:i==3?64:128);}else s->t[i]--;}}
static inline void pp_timers(pp_core*c,uint64_t dt){pp_state*s=&c->s;uint64_t main=(s->io[0x3b]&128)?62500u:512u,sub=2000000u;unsigned m=s->io[0x29];if(!(s->io[0x27]&128))pp_timer(c,0,dt,main);if(!(s->io[0x28]&128))pp_timer(c,1,dt,main);uint64_t p=m&32?sub:main;pp_timer(c,2,dt,p);uint64_t chain=p*(s->latch[2]?s->latch[2]:1);pp_timer(c,3,dt,m&8?main:chain);pp_timer(c,4,dt,m&16?sub:chain);}
static inline bool pp_run(pp_core*c,uint32_t cycles){pp_state*s=&c->s;s->credit+=(int64_t)cycles*512;while(s->credit>0&&!s->illegal){uint64_t dt=pp_div(c);if(!s->stop){if(!s->wait){if(s->pc<0xb000){s->illegal=1;s->op=0xff;break;}dt*=pp_exec(c);}pp_timers(c,dt);}s->clock+=dt;s->credit-=dt;if(!(s->p&PP_I)){unsigned r=s->io[0x3c]&s->io[0x3e],q=s->io[0x3d]&s->io[0x3f];for(unsigned i=0;i<8;i++)if(r&(1u<<i)){s->io[0x3c]&=~(1u<<i);pp_irq(c,6+2*i);break;}if(!r)for(unsigned i=0;i<6;i++)if(q&(1u<<i)){s->io[0x3d]&=~(1u<<i);pp_irq(c,22+2*i);break;}}}return !s->illegal;}
static inline uint32_t pp_tone(pp_core*c){return c->s.clock-c->s.edge>(uint64_t)PP_HZ*512/25?0:c->s.hz;}
static inline uint8_t pp_seg(pp_core*c,unsigned byte,unsigned bit){return (c->s.io[0x39]&8)&&((c->s.lcd[byte]>>bit)&1)?3:0;}
static inline void pp_frame(pp_core*c,uint8_t *p,uint8_t *digits){static const uint8_t base[]={51,103,139,175};for(unsigned y=0;y<30;y++)for(unsigned x=0;x<36;x++){unsigned j=29-y;p[y*36+x]=pp_seg(c,base[j/8]-x,j%8);}for(unsigned x=0;x<5;x++){unsigned k=140+4*(4-x);uint8_t d=0;const uint8_t bytes[]={3,0,0,1,2,2,1},bits[]={6,6,7,7,7,6,6};for(unsigned i=0;i<7;i++)if(pp_seg(c,k+bytes[i],bits[i]))d|=1u<<i;digits[x]=d;}digits[5]=!!pp_seg(c,168,7);digits[6]=!!pp_seg(c,174,7);digits[7]=!!pp_seg(c,171,7);}
