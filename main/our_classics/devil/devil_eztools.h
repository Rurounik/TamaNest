#pragma once
#include "tnx_r38_runtime.hpp"
// R29: exact R55 TNX image is authenticated by devil_open.
// N22 is native scheduled evolution minutes; N23 is native wake-day delay.
// Never write N23, identity, Devil Power, flags, pending events, or clock.
// Special mischief and final-form return are intentionally not accelerated.
namespace tnx9 {
enum DevilEzCommand { DEVIL_EZ_CARE=1, DEVIL_EZ_GROW=2 };
inline unsigned devil_ez_word(const Runtime &r,unsigned a) {
    return unsigned(r.ram[a]) | (unsigned(r.ram[a+1])<<4) |
           (unsigned(r.ram[a+2])<<8) | (unsigned(r.ram[a+3])<<12);
}
inline bool devil_ez_apply(Runtime &r,unsigned cmd) {
    if (!r.reader.active() || r.reader.fault() || r.fault || !r.halted ||
        r.keys!=15 || r.ram[0x98]!=1 || r.ram[0x8c]!=1 ||
        r.ram[0x99] || r.ram[0x93] || r.ram[0xac] ||
        r.ram[0x109] || r.ram[0x125] || r.ram[0x177] ||
        r.ram[0xd10] || r.ram[0x78]!=1) return false;
    unsigned ch=r.ram[6],flags=devil_ez_word(r,0x20);
    if(ch<1||ch>12|| (flags&(2u|4u|8u|448u)) ||
       (r.ram[0x86]&8u) || devil_ez_word(r,0x74)) return false;
    if(r.ram[3]>4 || r.ram[2]>8) return false;
    if(cmd==DEVIL_EZ_CARE){r.ram[3]=4;r.ram[2]=8;return true;}
    if(cmd!=DEVIL_EZ_GROW)return false;
    // A native scheduled evolution without a target can end the life.
    // Read the original conditions for the only conditional scheduled
    // branch (5 -> 11). Do not set the qualification or select a form.
    if(ch==5){
        unsigned dp=r.ram[0]+16u*r.ram[1];
        if(dp>20 || dp<14 || r.ram[2]<7)return false;
    } else if(ch!=1&&ch!=2&&ch!=3&&ch!=4&&ch!=7) return false;
    unsigned minutes=devil_ez_word(r,0x68),days=devil_ez_word(r,0x24);
    // Positive countdown or not-yet-armed countdown with a pending native
    // day delay. Never turn a terminal or already due countdown into a new one.
    if(minutes==1 || minutes==0 || (minutes>=0x8000u &&
       (minutes!=0xffffu || !days || days>=0x8000u)))return false;
    r.ram[0x68]=1;r.ram[0x69]=0;r.ram[0x6a]=0;r.ram[0x6b]=0;
    return true;
}
}
