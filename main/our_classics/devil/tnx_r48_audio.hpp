#pragma once
#include "tnx_r38_runtime.hpp"
namespace tnx9 {
// Host adapter: no gameplay decisions. Bind only the R55 container.
struct R48Midi { uint32_t offset, size; const char* name; };
inline constexpr R48Midi r48_midis[26]={
 {786048,120,"h_shake"},
 {786168,169,"badend"},
 {786337,111,"radio"},
 {786448,198,"rain"},
 {786646,91,"hanabi1"},
 {786737,105,"hanabi2"},
 {786842,142,"snow"},
 {786984,133,"angel"},
 {787117,151,"g_fai"},
 {787268,176,"g_suc"},
 {787444,154,"g_start"},
 {787598,211,"goodend1"},
 {787809,219,"goodend2"},
 {788028,103,"angry"},
 {788131,148,"trick2"},
 {788279,456,"trick1"},
 {788735,164,"god"},
 {788899,88,"button"},
 {788987,198,"open1"},
 {789185,87,"open2"},
 {789272,80,"reset"},
 {789352,199,"birth"},
 {789551,325,"meta"},
 {789876,1861,"title"},
 {791737,205,"call"},
 {791942,232,"joy"}
};
struct R48AudioEvent {int id=-1;uint32_t ticks=0;};
class R48Audio {
 const uint8_t* data_=nullptr;int last_=-2,seq_=-1;
public:
 bool bind(const uint8_t* im,size_t n){data_=nullptr;invalidate();Reader test;if(!test.load(im,n)||n!=1050272||be32(im+24)!=0x4212106fu||be32(im+28)!=0x667c8f63u)return false;data_=im+65568;return true;}
 void invalidate(){last_=-2;seq_=-1;} // call after restore or resume
 const uint8_t* midi(unsigned id,size_t& n)const{n=0;if(!data_||id>=26)return nullptr;n=r48_midis[id].size;return data_+r48_midis[id].offset;}
 bool sample(const Runtime& r,R48AudioEvent& out){if(!data_||!r.halted||r.fault)return false;auto& m=r.ram;int id=(m[0x12a]|(m[0x12b]<<4))-1,seq=m[0x12c];if(id<0||id>=26||m[0xc3]||!m[0xb5])id=-1;if(id==last_&&seq==seq_)return false;
  uint32_t ticks=0;if(id>=0){uint32_t base=0x1a00*64+id*512,ptr=0;for(int j=0;j<5;j++)ptr|=uint32_t(m[0xb8+j])<<(4*j);if(ptr<2*base+4||ptr>2*(base+512)||(ptr-2*base)%4)id=-1;else{unsigned run=(ptr-2*base)/4-1;for(unsigned k=0;k<run;k++)ticks+=data_[base+2*k+1];unsigned d=data_[base+2*run+1],rem=m[0xb6]|(m[0xb7]<<4);if(!d||rem>d)id=-1;else ticks+=d-rem;}}
  out={id,ticks};last_=id;seq_=seq;return true;
 }
};
// Pre-rendered 22.05 kHz mono PCM playback, fixed-point interpolation. Caller
// loads WAV PCM (not header) on control task, holds immutable buffer, swaps only
// at audio-buffer boundary. No filesystem access in the real-time sample path.
struct R48Pcm {const int16_t* pcm=nullptr;size_t count=0;uint64_t position=0,step=0;
 bool start(const int16_t* p,size_t n,uint32_t ticks,unsigned rate){stop();if(!p||!n||!rate)return false;pcm=p;count=n;position=(uint64_t(ticks)*22050u<<16)/32;step=(uint64_t(22050)<<16)/rate;return true;}
 void stop(){pcm=nullptr;count=position=step=0;}
 int16_t next(unsigned gainQ8=1024){if(!pcm||position>>16>=count)return 0;size_t i=position>>16;unsigned f=position&65535;int32_t a=pcm[i],b=i+1<count?pcm[i+1]:0;int64_t v=((int64_t(a)*(65536-f)+int64_t(b)*f)*gainQ8)/(65536*256LL);position+=step;return int16_t(std::max<int64_t>(-32768,std::min<int64_t>(32767,v)));}
};
}
