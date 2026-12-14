#pragma once
#include <cstdint>
namespace tnx9 {
// Explicit TNX v2 control-flow extension. CPU owns registers, stack and timing.
// Feed each executed PSET into pset(); call complete() after every non-PSET.
// Only enable for a validated v2 image; normal S48 and v1 retain original behavior.
class Paging {
  bool extended_=false, deferred_=false;
  uint8_t page_=1; int8_t prefix_=-1;
public:
  explicit Paging(bool extended=false):extended_(extended){}
  void reset(uint16_t pc=0x100){complete(pc);}
  void complete(uint16_t next_pc){page_=uint8_t(next_pc>>8);prefix_=-1;deferred_=false;}
  void pset(uint16_t pc,uint16_t opcode){
    const uint8_t low=uint8_t(opcode&31);
    if(extended_ && prefix_>=0){page_=uint8_t((unsigned(prefix_)<<5)|low);prefix_=-1;}
    else {page_=uint8_t((extended_?((pc>>13)<<5):0)|low);prefix_=(extended_&&low>=28)?int8_t(low&3):-1;}
    deferred_=true;
  }
  bool defer_irq()const{return deferred_;} // combine with existing EI/IRQ rules
  uint8_t page()const{return page_;}
  int8_t prefix()const{return prefix_;}
  uint16_t jump(uint8_t low)const{return uint16_t((uint16_t(page_)<<8)|low);}
  uint16_t bank_mask()const{return extended_?0x7000:0x1000;}
  uint16_t call(uint16_t pc,uint8_t low)const{return uint16_t((pc&bank_mask())|((page_&15)<<8)|low);}
  uint16_t ret(uint16_t pc,uint16_t stack_low12)const{return uint16_t((pc&bank_mask())|(stack_low12&0xfff));}
  uint16_t irq(uint16_t pc,uint16_t vector_low12)const{return ret(pc,vector_low12);}
  // Save/restore page/prefix/deferred state only if snapshots can occur mid-instruction sequence.
  bool restore(uint8_t page,int8_t prefix,bool deferred){
    if(page>127||(!extended_&&page>31)||prefix<-1||prefix>3||(!extended_&&prefix!=-1)||(prefix>=0&&!deferred))return false;
    page_=page;prefix_=prefix;deferred_=deferred;return true;
  }
};
}
