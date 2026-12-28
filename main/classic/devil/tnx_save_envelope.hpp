#pragma once
#include <cstdint>
#include <cstddef>
#include <cstring>
#include "tnx9_reader.hpp"
namespace tnx9 {
// Envelope only: core owns payload encoding/validation, CPU snapshot and SD I/O.
// Model schema 1 is NOT the real firmware schema. Caller supplies SHA-256 of image.
constexpr size_t save_header=60, save_max_payload=65536;
inline void save_be(uint8_t* p,uint64_t v,unsigned n){while(n){p[--n]=uint8_t(v);v>>=8;}}
inline uint64_t save_read(const uint8_t* p,unsigned n){uint64_t v=0;while(n--)v=(v<<8)|*p++;return v;}
inline uint32_t save_crc(const uint8_t* header,const uint8_t* payload,size_t n){
 uint32_t c=0xffffffffu;
 auto add=[&](uint8_t b){c^=b;for(unsigned i=0;i<8;++i)c=(c>>1)^((0u-(c&1u))&0xedb88320u);};
 for(size_t i=0;i<56;++i)add(header[i]);
 for(size_t i=0;i<n;++i){add(payload[i]);}return ~c;
}
struct SaveView{const uint8_t* payload=nullptr;size_t size=0;uint64_t sequence=0;};
inline bool save_parse(const uint8_t* p,size_t n,const uint8_t* rom_sha,uint16_t schema,SaveView& out){
 out={};if(!p||!rom_sha||!schema||n<save_header||std::memcmp(p,"TNXSAVE1",8)||save_read(p+8,2)!=1||save_read(p+10,2)!=schema||std::memcmp(p+16,rom_sha,32))return false;
 size_t s=be32(p+12);if(!s||s>save_max_payload||s!=n-save_header||be32(p+56)!=save_crc(p,p+60,s))return false;
 out={p+60,s,save_read(p+48,8)};return true;
}
inline bool save_write(uint8_t* out,size_t capacity,const uint8_t* data,size_t n,const uint8_t* rom_sha,uint16_t schema,uint64_t seq){
 if(!out||!data||!rom_sha||!schema||!n||n>save_max_payload||capacity<save_header+n)return false;
 // output and input must not overlap; caller owns both buffers.
 std::memcpy(out,"TNXSAVE1",8);save_be(out+8,1,2);save_be(out+10,schema,2);save_be(out+12,n,4);std::memcpy(out+16,rom_sha,32);save_be(out+48,seq,8);std::memcpy(out+60,data,n);save_be(out+56,save_crc(out,out+60,n),4);return true;
}
// Choose latest valid checkpoint among two independently read slots. Caller validates payload
// semantics too before using a slot; ties choose A; sequence rollover is not supported.
inline int save_choose(bool valid_a,const SaveView& a,bool valid_b,const SaveView& b){return valid_a?((valid_b&&b.sequence>a.sequence)?1:0):(valid_b?1:-1);}
}
