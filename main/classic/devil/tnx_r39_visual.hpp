#pragma once
#include "tnx_r38_runtime.hpp"
namespace tnx9 {
// Display-only projection of native RAM. Sample only at a completed HALT.
// 0..7 = physical icon row order; attention is not a selectable action.
inline uint8_t r39_icon_bits(const Runtime& r) {
 return uint8_t(r.ram[0x133]|(r.ram[0x134]<<4));
}
struct R39Visual {
 std::array<uint32_t,16> rows{};uint8_t icons=0;bool valid=false;
 bool sample(const Runtime& r){if(!r.halted||r.fault)return false;std::array<uint32_t,16> v{};for(unsigned y=0;y<16;++y)for(unsigned x=0;x<32;++x)v[y]|=uint32_t(r.lcd[y*32+x]&1)<<x;uint8_t bits=r39_icon_bits(r);bool change=!valid||v!=rows||bits!=icons;rows=v;icons=bits;valid=true;return change;}
};
}
