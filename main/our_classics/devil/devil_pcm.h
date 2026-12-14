#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include "devil_bank.h"
/* One control producer, one codec consumer. One shared command per commit.
 * The codec snapshots the PSRAM pointer for a complete buffer. No SD access,
 * wait, state mutation on the CPU, or allocation on that path. */
static const uint8_t *d48_bank;
static uint32_t d48_readers,d48_command,d48_serial;
/* Q8 gain per original Java sound; measured against the exact D48_CRC
 * bank. 22000 peak target, maximum 64x gain on very quiet effects.
 * Source assets and event timing remain unchanged. */
static const uint16_t d48_gain_q8[26]={5046,4809,5046,7147,5298,6793,5046,5046,4809,5046,5046,4809,5046,3782,5046,4809,5046,4809,5046,6793,5046,16384,16384,2067,5046,3607};
/* R53 bank has its own normalization, preserving existing Java levels. */
static const uint16_t d53_gain_q8[26]={1310,1310,1310,1310,1796,1310,1310,1310,1310,1310,1310,1310,1310,1310,1310,1310,1310,1796,1310,1796,1433,1310,1310,2255,1433,1310};
static uint32_t d48_physical;
static uint32_t d48_filter;
static struct { uint32_t last,at,end;unsigned half,gain,filter;int32_t lp; } d48_mix;
static inline void d48_set_filter(unsigned mode){
    __atomic_store_n(&d48_filter,mode<3u?mode:0u,__ATOMIC_RELEASE);
}
static inline void d48_submit(int id,unsigned ticks){
    const unsigned tag=(++d48_serial&65535u)<<16;
    unsigned value=id>=0&&id<26&&ticks<2048?((ticks<<5)|(unsigned)(id+1)):0;
    __atomic_store_n(&d48_command,tag|value,__ATOMIC_RELEASE);
}
static inline void d54_attach(const uint8_t *bank,unsigned physical){
    __atomic_store_n(&d48_physical,physical,__ATOMIC_RELEASE);
    d48_submit(-1,0);
    __atomic_store_n(&d48_bank,bank,__ATOMIC_SEQ_CST);
}
static inline void d48_attach_mode(const uint8_t *p,bool pie){d54_attach(p,pie?1u:0u);}
static inline void d48_attach(const uint8_t *bank){d48_attach_mode(bank,false);}
static inline void d48_detach(void){
    __atomic_store_n(&d48_bank,NULL,__ATOMIC_SEQ_CST);
}
static inline bool d48_busy(void){return __atomic_load_n(&d48_readers,__ATOMIC_SEQ_CST)!=0;}
static inline const uint8_t *d48_begin(void){
    if(!__atomic_load_n(&d48_bank,__ATOMIC_ACQUIRE))return NULL;
    __atomic_add_fetch(&d48_readers,1,__ATOMIC_SEQ_CST);
    const uint8_t *p=__atomic_load_n(&d48_bank,__ATOMIC_SEQ_CST);
    if(!p){__atomic_sub_fetch(&d48_readers,1,__ATOMIC_SEQ_CST);return NULL;}
    const uint32_t cmd=__atomic_load_n(&d48_command,__ATOMIC_ACQUIRE);
    if(cmd!=d48_mix.last){
        d48_mix.last=cmd;d48_mix.half=0;d48_mix.at=d48_mix.end=0;d48_mix.gain=0;d48_mix.lp=0;
        unsigned key=cmd&31u,skip=((cmd>>5)&2047u)*500u;
        if(key&&key<=26){d48_mix.at=d48_start[key-1]+skip;d48_mix.end=d48_start[key];unsigned profile=__atomic_load_n(&d48_physical,__ATOMIC_ACQUIRE);d48_mix.gain=profile==2u?256u:profile?d53_gain_q8[key-1]:d48_gain_q8[key-1];}
    }
    unsigned filter=__atomic_load_n(&d48_filter,__ATOMIC_ACQUIRE);
    if(filter!=d48_mix.filter){d48_mix.filter=filter;d48_mix.lp=0;}
    return p;
}
static inline int16_t d48_next(const uint8_t *p,int level){
    if(!p||d48_mix.at>=d48_mix.end)return 0;
    uint32_t i=d48_mix.at;
    int v=d48_lut[p[i]];
    if(d48_mix.half){v=(v+(i+1<d48_mix.end?d48_lut[p[i+1]]:0))/2;++d48_mix.at;}
    d48_mix.half^=1u;
    v=v*(int)d48_mix.gain/256;
    /* PCM is already sampled audio: the Classics tone synthesizers are not
     * suitable here. Equivalent output-only profiles: raw, low-pass, and
     * mild clarity boost. The Piezo path still uses the original filters. */
    d48_mix.lp+=(v-d48_mix.lp)*3/5;
    if(d48_mix.filter==1u)v=d48_mix.lp;
    else if(d48_mix.filter==2u)v+=(v-d48_mix.lp)/4;
    if(level<=0)return 0;
    if(level>100)level=100;
    v=v*level/100;
    return (int16_t)(v>32767?32767:v< -32768?-32768:v);
}
static inline void d48_end(const uint8_t *p){if(p)__atomic_sub_fetch(&d48_readers,1,__ATOMIC_SEQ_CST);}
