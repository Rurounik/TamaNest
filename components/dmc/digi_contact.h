// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "dmc.h"

// One physical record is eight little-endian words. The last is the
// 16-bit sum of the other seven. No game or battle state lives here.
namespace digi_contact {
static_assert(DMC_PACKET==8*sizeof(uint16_t));
inline uint16_t checksum(const uint16_t *words) {
    unsigned sum=0;
    for(unsigned i=0;i<7;i++) sum+=words[i];
    return uint16_t(sum);
}
inline bool valid(const uint16_t *words,uint8_t service) {
    unsigned lo=0x4744,hi,first=0;
    switch(service){
        case DMC_PORT_COLOR:  hi=0x4c43; break;
        case DMC_PORT_PEN:    hi=0x4470; first=0x10; break;
        case DMC_PORT_JOGRES: hi=0x4470; first=0x14; break;
        case DMC_PORT_XROS:   hi=0x5758; first=0x20; break;
        case DMC_PORT_D3:     lo=0x4433; hi=0x3235; break;
        case DMC_PORT_ARK:    lo=0x4441; hi=0x3235; break;
        case DMC_PORT_25:     lo=0x4456; hi=0x3532; break;
        default: return false;
    }
    if(words[0]!=lo || words[1]!=hi) return false;
    // Keep the native failure/cancel records available to the guest.
    if(unsigned(words[2])-first>=4 && words[2]!=0xf0 && words[2]!=0xf1) return false;
    return words[7]==checksum(words);
}
inline bool encode(const uint16_t *words,uint8_t service,uint8_t *bytes) {
    if(!valid(words,service)) return false;
    for(unsigned i=0;i<8;i++){
        bytes[2*i]=uint8_t(words[i]);
        bytes[2*i+1]=uint8_t(words[i]>>8);
    }
    return true;
}
inline bool decode(const uint8_t *bytes,uint8_t service,uint16_t *words) {
    for(unsigned i=0;i<8;i++) words[i]=bytes[2*i] | (uint16_t(bytes[2*i+1])<<8);
    return valid(words,service);
}
}
