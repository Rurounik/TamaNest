#pragma once
#include "tnx_r38_runtime.hpp"
#include "tnx_save_envelope.hpp"
namespace tnx9 {
// Runtime-specific, portable snapshot. Not the Python schema or ordinary Classic save.
constexpr uint16_t r38_schema=43;
constexpr size_t r38_fields=32, r38_payload=r38_fields*8+2048+64, r38_save_size=save_header+r38_payload;
inline bool r38_checkpoint(const Runtime& r,const uint8_t* sha,uint64_t seq,uint8_t* out,size_t n,uint8_t* p){
 if(!r.reader.active()||r.fault||r.reader.fault())return false;
 std::memset(p,0,r38_payload);
 uint64_t f[r38_fields]={r.pc,r.x,r.y,r.a,r.b,r.sp,r.keys,r.factor,r.z,r.c,r.I,r.pending,r.halted,r.defer,r.cycles,r.nextirq,r.irqs,r.sleepcycles,r.merged,r.sec_events,r.max_active,r.lastwake,r.audio_anchor,r.minsp,r.paging.page(),uint64_t(r.paging.prefix()+1),r.paging.defer_irq(),r.reader.pointer(),r.reader.upper_pointer(),r.tone.staged_pitch(),r.tone.pitch(),r.frame_generation};
 for(unsigned i=0;i<r38_fields;++i)save_be(p+8*i,f[i],8);
 for(unsigned i=0;i<4096;++i)p[8*r38_fields+i/2]|=(r.ram[i]&15)<<(4*(i&1));
 for(unsigned i=0;i<512;++i)p[8*r38_fields+2048+i/8]|=(r.lcd[i]&1)<<(i&7);
 return save_write(out,n,p,r38_payload,sha,r38_schema,seq);
}
inline bool r38_restore(Runtime& r,const uint8_t* sha,const uint8_t* data,size_t n,uint64_t& seq,Runtime& q){
 if(!r.reader.active()||r.reader.version()!=3)return false;
 SaveView v;if(!save_parse(data,n,sha,r38_schema,v)||v.size!=r38_payload)return false;
 uint64_t f[r38_fields];for(unsigned i=0;i<r38_fields;++i)f[i]=save_read(v.payload+8*i,8);
 if(f[0]>=32768||f[1]>=4096||f[2]>=4096||f[3]>15||f[4]>15||f[5]>255||f[6]>15||f[7]>15||f[23]>256||f[24]>127||f[25]>4||f[26]>1||f[27]>0xfffff||f[28]>0xfffff||f[29]>255||f[30]>127)return false;
 for(unsigned i=8;i<=13;++i)if(f[i]>1)return false;
 if(!f[15]||f[15]%32768||f[22]>f[14]/32768||f[21]>f[14]||f[17]>f[14]||(f[25]&&!f[26])||f[14]>UINT64_MAX-32768||f[15]>UINT64_MAX-32768)return false;
 q=r;q.pc=f[0];q.x=f[1];q.y=f[2];q.a=f[3];q.b=f[4];q.sp=f[5];q.keys=f[6];q.factor=f[7];q.z=f[8];q.c=f[9];q.I=f[10];q.pending=f[11];q.halted=f[12];q.defer=f[13];q.cycles=f[14];q.nextirq=f[15];q.irqs=f[16];q.sleepcycles=f[17];q.merged=f[18];q.sec_events=f[19];q.max_active=f[20];q.lastwake=f[21];q.audio_anchor=f[22];q.minsp=f[23];q.frame_generation=f[31];
 if(!q.paging.restore(f[24],int(f[25])-1,f[26])||!q.reader.restore(f[27],false,f[28])||!q.tone.restore(f[29],f[30],f[30]!=0))return false;
 for(unsigned i=0;i<4096;++i)q.ram[i]=(v.payload[8*r38_fields+i/2]>>(4*(i&1)))&15;
 for(unsigned i=0;i<512;++i)q.lcd[i]=(v.payload[8*r38_fields+2048+i/8]>>(i&7))&1;
 // Require consistency with the committed tone state in the memory mirror.
 if((q.ram[0xd06]|q.ram[0xd07]<<4)!=q.tone.staged_pitch()||bool(q.ram[0xd08]==1)!=q.tone.enabled())return false;
 q.fault=false;q.fault_pc=q.fault_opcode=0;r=q;seq=v.sequence;return true;
}
}
