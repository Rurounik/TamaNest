#pragma once
#include <cstdint>
#include <cstddef>
#include <cstring>
namespace tnx9 {
// Memory-backed reader; caller owns image lifetime. No game-specific behavior.
inline uint32_t be32(const uint8_t* p) {
  return (uint32_t(p[0])<<24)|(uint32_t(p[1])<<16)|(uint32_t(p[2])<<8)|p[3];
}
inline uint32_t crc32(const uint8_t* p,size_t n) {
  uint32_t c=0xffffffffu;
  while(n--) { c^=*p++; for(unsigned i=0;i<8;++i) c=(c>>1)^((0u-(c&1u))&0xedb88320u); }
  return ~c;
}
class Reader {
  const uint8_t *code_=nullptr,*data_=nullptr;
  size_t size_=0,code_size_=0; uint32_t version_=0; uint32_t ptr_=0,upper_ptr_=0; bool fault_=false;
public:
  bool load(const uint8_t* p,size_t n) {
    code_=data_=nullptr;size_=code_size_=0;version_=0;reset();
    if(!p || n<32 || std::memcmp(p,"TNX9S48\0",8)!=0 || be32(p+12)!=32) return false;
    const uint32_t version=be32(p+8); const size_t cs=be32(p+16),s=be32(p+20);
    if(!((version==1 && cs==16384) || (version==2 && (cs==32768 || cs==65536)) || (version==3 && cs==65536))) return false;
    if(n<32+cs || !s || s>(version==3?1048576u:524288u) || (version==3 && s<=524288u) || s!=n-32-cs) return false;
    const uint8_t *c=p+32,*d=c+cs;
    if(crc32(c,cs)!=be32(p+24)||crc32(d,s)!=be32(p+28))return false;
    for(size_t i=0;i<cs;i+=2) if(c[i]&0xf0)return false;
    code_=c;data_=d;size_=s;code_size_=cs;version_=version;return true;
  }
  size_t code_words() const {return code_size_/2;}
  uint32_t version() const {return version_;}
  const uint8_t *image_begin()const{return code_?code_-32:nullptr;}
  bool active() const {return code_!=nullptr;}
  void reset(){ptr_=upper_ptr_=0;fault_=false;}
  bool fault()const{return fault_;}
  uint32_t pointer()const{return ptr_;}
  uint32_t upper_pointer()const{return upper_ptr_;}
  // Required if saving a live CPU snapshot (otherwise resume from a known frame boundary).
  bool restore(uint32_t ptr,bool fault,uint32_t upper=0){if(!active()||ptr>0xfffffu||upper>0xfffffu||(version_<3&&upper))return false;ptr_=ptr;upper_ptr_=upper;fault_=fault;return true;}
  bool fetch(uint16_t pc,uint16_t& out)const {
    if(!active()||pc>=code_words())return false;
    out=uint16_t((uint16_t(code_[2*pc])<<8)|code_[2*pc+1]);return true;
  }
  // Return false for all other addresses so existing hardware handlers remain unchanged.
  bool read(uint16_t addr,uint8_t& out){
    if(!active())return false;
    if(version_==3 && addr>=0xd0a && addr<=0xd0f){
      if(addr<0xd0f){out=uint8_t((upper_ptr_>>(4*(addr-0xd0a)))&15);return true;}
      size_t i=524288u+(upper_ptr_>>1);
      if(i>=size_){fault_=true;out=15;return true;}
      out=uint8_t((data_[i]>>(4*(upper_ptr_&1)))&15);upper_ptr_=(upper_ptr_+1)&0xfffffu;return true;
    }
    if(addr<0xd00||addr>0xd05)return false;
    if(addr<0xd05){out=uint8_t((ptr_>>(4*(addr-0xd00)))&15);return true;}
    if(size_t(ptr_>>1)>=size_ || (ptr_>>1)>=524288u){fault_=true;out=15;return true;}
    out=uint8_t((data_[ptr_>>1]>>(4*(ptr_&1)))&15);ptr_=(ptr_+1)&0xfffffu;return true;
  }
  bool write(uint16_t addr,uint8_t v){
    if(!active())return false;
    if(version_==3 && addr>=0xd0a && addr<=0xd0f){
      if(addr==0xd0f){fault_=true;return true;}
      const unsigned sh=4*(addr-0xd0a);upper_ptr_=(upper_ptr_&~(15u<<sh))|(uint32_t(v&15)<<sh);return true;
    }
    if(addr<0xd00||addr>0xd05)return false;
    if(addr==0xd05){fault_=true;return true;} // Read-only port.
    const unsigned sh=4*(addr-0xd00);ptr_=(ptr_&~(15u<<sh))|(uint32_t(v&15)<<sh);return true;
  }
};
}
