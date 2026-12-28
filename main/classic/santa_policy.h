/* R53: exact TNX128 guest ABI. No gameplay in host. */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#define TN_SANTA_CRC 0xA51F576Au
#define TN_SANTA_BYTES 131072u
#define TN_SANTA_HALT_PC 0x0D30u
#define TN_SANTA_FILENAME "SantaclautchiR53.bin"
#define TN_SANTA_SAVE_SLUG "santa128r53"
/* Civil date encoded MMDDYY; 2000–2099. */
static inline bool tn_santa_date_valid(const uint8_t *r) {
    for (unsigned i=0;i<6;++i) if (r[i]>9) return false;
    unsigned m=10*r[0]+r[1], d=10*r[2]+r[3], y=10*r[4]+r[5];
    const unsigned days[12]={31,28,31,30,31,30,31,31,30,31,30,31};
    return m>=1 && m<=12 && d>=1 && d<=days[m-1]+(m==2 && y%4==0);
}
static inline bool tn_santa_safe(const ep_state *s) {
    if (!s || s->pc != TN_SANTA_HALT_PC || s->npc != TN_SANTA_HALT_PC ||
        s->halt != 1 || s->sp || s->delay || s->keys || s->illegal ||
        s->ram[6] != 7 || s->ram[7] != 7 || s->x > 4095 || s->y > 4095 ||
        s->a > 15 || s->b > 15 || s->f > 15 || s->sound_on > 1 || s->sound_live > 1 ||
        s->env_step > 7 || s->shot > 2048 || s->env_count > 4096 || s->swl > 9 || s->swh > 9 ||
        s->osc_phase < 0 || s->osc_phase > 1060000 || s->sw_phase < 0 || s->sw_phase > 32768 ||
        s->tm_phase < 0 || s->tm_phase > 128 || s->pt_phase < 0 || s->pt_phase > 128) return false;
    for (unsigned i=0;i<sizeof s->ram;++i) if (s->ram[i]>15) return false;
    for (unsigned i=0;i<sizeof s->vram;++i) if (s->vram[i]>15) return false;
    for (unsigned i=0;i<sizeof s->io;++i) if (s->io[i]>15) return false;
    /* Scheduler is saved only in the low-clock HALT state. */
    const uint8_t *r=s->ram;
    /* Reject malformed gameplay fields before loading a HALT. These are range
       checks only: don't impose new rules on legitimately transitional states. */
    if (r[2]>11 || r[3]>4 || r[4]>7 || r[5]>12 || r[8]>4 || r[9]>4 ||
        r[10]>4 || r[11]>4 || r[18]>1 || r[19]>9 || r[20]>9 ||
        r[21]>9 || r[22]>9 || r[23]>7 || r[24]>5 || r[25]>1 ||
        r[31]>3 || r[32]>1 || r[0x5f]>1 || r[0x60]>11 || r[0x61]>3 ||
        r[0x62]>8 || r[0x63]>4 || r[0x65]>6 || r[0x66]>1 || r[0x67]>1 ||
        r[0x68]>1 || r[0x69]>1 || r[0x6a]>14 || r[0x6b]>1 || r[0x6c]>1 ||
        r[0xa0]>1 || r[0xa1]>1 || r[0xa3]>1 || r[0xa6]>2 ||
        r[0xab]>1 || r[0xac]>8 || !(r[0xa7]|r[0xa8]|r[0xa9]|r[0xaa]) || !(r[0x58] | r[0x59]) || !(r[0x98] | r[0x99] | r[0x9a] | r[0x9b])) return false;
    unsigned halfweight=r[0x8c]+16u*r[0x8d]+256u*r[0x8e]+4096u*r[0x8f];
    if (halfweight<200 || halfweight>1999) return false;
    /* Cache is validated only for persistence integrity, not used to run gameplay.
       Zero cached weight means the guest will recompute before using it. */
    unsigned cw=r[0x25]+16u*r[0x26]+256u*r[0x27];
    if (cw) {
        if (cw<200 || cw>1999 || r[0x21]>8 || r[0x22]>4 || r[0x23]>6 || r[0x24]>3 || r[0x2c]>2) return false;
        unsigned cn=(r[0x21]>4?r[0x21]-4:0)+r[0x22]+r[0x23]+r[0x24]+1;
        uint32_t cq=r[0x28]+16u*r[0x29]+256u*r[0x2a]+4096u*r[0x2b]+65536u*r[0x2c];
        if (cq!=(28u*cn*65536u+cw/2)/cw) return false;
    }
    for (unsigned i=0x50;i<0x56;++i) if (r[i]>7 && r[i]!=15) return false;
    if (r[12]>2 || r[13]>9 || 10u*r[12]+r[13]>23 || r[14]>5 || r[15]>9 || r[16]>5 || r[17]>9) return false;
    if (r[5]==7) {
        unsigned ph=r[0xa2], left=r[0xb0]+16u*r[0xb1]+256u*r[0xb2]+4096u*r[0xb3];
        const unsigned duration[7]={0,8,8,8,8,45,72};
        if (ph>6 || r[23]!=(ph!=0) || (ph && (!left || left>duration[ph] || r[0x5d]>5))) return false;
    }
    if (r[5]==9 && (r[23]>1 || r[24]>1 || r[31]<1 || r[0xa2]<1 || r[0xa2]>3 || (r[23]==1 && r[31]!=1))) return false;
    /* An autonomous meal may resume only a quiescent, non-editing screen. */
    if (r[5]==9 && r[23]==1) {
        unsigned mode=r[0x38], page=r[0x39], choice=r[0x3a];
        if (mode>8 || mode==6 || page>7 || choice>5 || r[25]) return false;
        if ((mode==1 && page>2) || (mode==2 && page==0 && choice>1) ||
            (mode==3 && (page || choice>1)) || (mode==4 && (page || choice>2)) ||
            (mode==5 && page) || (mode==7 && page) || (mode==8 && page)) return false;
    }
    if (!tn_santa_date_valid(r+0xc0) || (r[5]==1 && r[23]>0 && r[25] && !tn_santa_date_valid(r+0xc6)) || r[0xce]>5 || (r[0xcf]!=0 && r[0xcf]!=8)) return false;
    if (r[0x2d]>1 || r[0x30]>1 || (r[0x31]!=0 && r[0x31]!=8)) return false;
    if ((s->io[0x70]&8) || r[0xbe]>1 || r[0xb8]>1 || r[0xb9]>15 || (r[0xd2]!=0 && r[0xd2]!=8) || r[0xd3]>3 || r[0xd8]>1 || r[0xd9]>1) return false;
    if (r[5]==4 && r[0xa2]==7) {
        unsigned left=r[0xb0]+16u*r[0xb1]+256u*r[0xb2]+4096u*r[0xb3];
        if (r[23] || r[24] || r[0xd1]>1 || (r[0xb9] && r[0xb9]!=8 && r[0xb9]!=9) || left<1 || left>(r[0xd0]||r[0xd1]?2:6)) return false;
    }
    if (r[5]==10 && (r[23]==1 || r[23]==2)) {
        unsigned ph=r[0xa2], left=r[0xb0]+16u*r[0xb1]+256u*r[0xb2]+4096u*r[0xb3];
        const unsigned duration[9]={0,17,1,2,1,1,32,39,72};
        if (ph<1 || ph>8 || !left || left>duration[ph] || (r[23]==2 && ph!=1)) return false;
    }
    if (r[5]==10 && r[23]>=3) {
        unsigned page=r[23], ph=r[0xa2], pos=4u*r[0xd4]+r[0xd5];
        unsigned left=r[0xb0]+16u*r[0xb1]+256u*r[0xb2]+4096u*r[0xb3];
        if (page>5 || r[0xd5]>3 || !left || !ph) return false;
        if (page==3 && (!r[0x66] || ph>2 || (ph==1 && left>33) || (ph==2 && left!=1))) return false;
        if (page==4 && (r[0x66] || ph!=1 || pos<16 || left!=1)) return false;
        if (page==5 && (r[0x66] || ph>4 || (ph==1 && (pos<16 || left!=1)) || (ph==2 && (pos<=32 || left!=1)) || (ph>=3 && (pos!=32 || left>(ph==3?6:70))))) return false;
    }
    if (r[5]==12) {
        const unsigned duration[6]={0,129,66,33,33,32};
        unsigned ph=r[0xa2], left=r[0xb0]+16u*r[0xb1]+256u*r[0xb2]+4096u*r[0xb3];
        if (r[0x69] || r[23] || r[4] || r[25] || ph<1 || ph>5 || !left || left>duration[ph] || r[0x60]>11) return false;
    }
    if (r[0xb9]) {
        const unsigned last[16]={0,6,5,3,7,1,0,3,15,15,6,1,10,5,15,7};
        unsigned sid=r[0xb9],mode=r[5],phase=r[0xa2],page=r[23];
        bool evolution=mode==10 && page==0 && ((sid==1 && (phase==4||phase==5))||(sid==2 && phase==8)||(sid==3 && phase==12));
        bool letter=mode==10 && page==1 && phase==7 && sid==1;
        bool rescue=mode==10 && page==5 && (phase==3||phase==4) && sid==4;
        bool intro=mode==4 && phase==7 && page==0 && (sid==8||sid==9);
        bool game=mode==4 && ((phase==4 && ((page==1&&sid==5)||(page==2&&sid==4)||(page==3&&sid==1))) || ((phase==5||phase==6)&&((page==3&&sid==1)||(page==1&&sid==7))));
        bool food=mode==9 && phase>=1 && phase<=3 && ((r[31]==1&&sid==6)||(r[31]==3&&sid==7)||(r[31]==1&&page==1&&r[0xa4]==0&&sid==8));
        bool death=mode==12 && ((phase==1&&sid==7)||(phase==2&&sid==10)||(phase==4&&sid==11));
        bool departure=mode==10 && page==3 && phase>=1 && phase<=2 && r[0x66] && sid>=12 && sid<=14 && !r[18];
        bool alert=((sid>=12 && sid<=14 && mode<=8 && !r[18])||(sid==12 && mode==11)) && r[0x69] && !phase;
        bool advent=mode==7 && page==1 && ((phase==5 && sid==1)||(phase>=2 && phase<=4 && sid==15));
        bool birth=sid==11 && (r[2]==0||r[2]==5||r[2]==9) && mode==0 && !phase && r[0xba]<=(r[2]==5?1:3);
        bool storage=sid==11 && ((mode==10 && page==1 && phase==8)||(mode==7 && page==1 && phase==6)||(mode==9 && r[31]==2 && phase>=1 && phase<=3)||(mode==4 && page==3 && (phase==5||phase==6)));
        if (!(evolution||game||food||intro||letter||rescue||death||alert||advent||departure||storage||birth) || r[0xa3] || (!birth && r[0xba]>((letter||(evolution&&sid==1)||(game&&sid==1)||(advent&&sid==1)||(mode==11&&sid==12))?10:(advent&&sid==15)?1:(food&&sid==8)?8:intro?3:storage?2:rescue?3:death?(sid==7?2:sid==10?4:1):last[sid])) || !(r[0xb4] | r[0xb5] | r[0xb6] | r[0xb7])) return false;
    } else if (s->sound_on) return false;
    /* Permanent zero margins shared by solo and pair scrolling. */
    for (unsigned base=0x100; base<=0x200; base+=0x100)
        for (unsigned i=0x40;i<0x100;++i) if (s->ram[base+i]) return false;
    return true;
}
static inline bool tn_santa_clock(const ep_state *s, int *secs) {
    const uint8_t *r=s->ram;
    unsigned h=10u*r[12]+r[13], m=10u*r[14]+r[15], sec=10u*r[16]+r[17];
    if (r[12]>2 || r[13]>9 || r[14]>5 || r[15]>9 || r[16]>5 || r[17]>9 || h>23) return false;
    *secs=(int)(h*3600u+m*60u+sec); return true;
}
