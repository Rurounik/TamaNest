#pragma once
#include <cstdint>
namespace tnx9 {
// Experimental optional physical tone peripheral; no song or game logic.
// Caller must only attach it to the TNX audio-enabled profile (R17+); R18 uses it in gameplay. No auto-clock.
class Tone {
 uint8_t pitch_=0,active_pitch_=0; bool gate_=false;
public:
 void reset(){pitch_=active_pitch_=0;gate_=false;}
 bool read(uint16_t addr,uint8_t& value)const{
  switch(addr){case 0xd06:value=pitch_&15;return true;case 0xd07:value=pitch_>>4;return true;case 0xd08:value=gate_;return true;default:return false;}
 }
 bool write(uint16_t addr,uint8_t value){
  value&=15;
  switch(addr){case 0xd06:pitch_=uint8_t((pitch_&0xf0)|value);return true;
  case 0xd07:pitch_=uint8_t((pitch_&0x0f)|(value<<4));return true;
  case 0xd08:gate_=(value==1&&pitch_>0&&pitch_<=127);active_pitch_=gate_?pitch_:0;return true;
  default:return false;}
 }
 uint8_t staged_pitch()const{return pitch_;}
 bool restore(uint8_t staged,uint8_t active,bool gate){if(gate?(active==0||active>127):(active!=0))return false;pitch_=staged;active_pitch_=active;gate_=gate;return true;}
 bool enabled()const{return gate_;}
 uint8_t pitch()const{return active_pitch_;}
};
}
