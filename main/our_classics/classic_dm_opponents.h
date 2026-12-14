/* Generate opponent states from locally supplied ROMs. Key script from
 * Rurounik dm_matrix.c, adapted by WavieGotchi in TamaNest 1.9.1
 * classic_game.c cls_dm_make (GPL-3.0). No ROM-derived states shipped. */
#ifndef TN_CLASSIC_DM_OPPONENTS_H
#define TN_CLASSIC_DM_OPPONENTS_H
#include "epson6200.h"
typedef bool (*cl_dm_yield_fn)(void);
static inline bool cl_dm_run_for(ep_cpu *c,unsigned ms,unsigned keys,cl_dm_yield_fn yield){
    const uint64_t end=c->s.ticks+ep_profile_wall_ticks(ms*1000ULL,c->osc3);
    ep_keys(c,keys);unsigned cnt=0;
    while(c->s.ticks<end&&!c->s.illegal){ep_step(c);if(!(++cnt&0x3fff)&&yield&&!yield())return false;}
    return !c->s.illegal;
}
static inline bool cl_dm_generate(ep_cpu *c,const uint8_t *rom,uint32_t size,ep_state out[2],cl_dm_yield_fn yield){
    static const struct {uint16_t ms;uint8_t keys;} seq[]={
        {1000,0},{100,2},{200,0},{100,5},{200,0},{100,4},{200,0},{100,2},{200,0},{100,1},{200,0}};
    ep_reset_profile(c,rom,size,EP_OSC3);
    for(unsigned i=0;i<sizeof seq/sizeof seq[0];i++)if(!cl_dm_run_for(c,seq[i].ms,seq[i].keys,yield))return false;
    if(!cl_dm_run_for(c,420000,0,yield))return false;
    /* Both species start from the same deterministic hatch state. */
    out[1]=c->s;
    for(unsigned species=3;species<=4;species++){
        if(species==4)c->s=out[1];
        c->s.ram[0xb]=(uint8_t)species;c->s.ram[0x8c]=1;
        if(!cl_dm_run_for(c,1000,0,yield))return false;
        for(unsigned i=0;i<10;i++)if(!cl_dm_run_for(c,(i&1)?200:100,(i&1)?0:(i<8?4:2),yield))return false;
        if(c->s.ram[9]!=5||c->s.ram[10]!=2||c->s.keys||(c->s.io[0x7d]&4))return false;
        out[species-3]=c->s;
    }
    return true;
}
#endif
