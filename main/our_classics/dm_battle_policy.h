#ifndef TN_DM_BATTLE_POLICY_H
#define TN_DM_BATTLE_POLICY_H
#include <stdint.h>
#include <stdbool.h>
/* Stock V1–V4 species IDs; MODs/translations retaining this layout share it. */
typedef enum { DM_STAGE_CHILD=0, DM_STAGE_ADULT=1, DM_STAGE_PERFECT=2, DM_STAGE_INVALID=3 } dm_stage;
typedef struct { uint8_t version, species; dm_stage stage; } dm_opponent;
typedef uint32_t (*dm_rng_fn)(void);
static inline dm_stage dm_species_stage(unsigned id){
    if(id>=3&&id<=4)return DM_STAGE_CHILD;
    if(id>=5&&id<=11)return DM_STAGE_ADULT;
    if(id>=12&&id<=14)return DM_STAGE_PERFECT;
    return DM_STAGE_INVALID;
}
static inline dm_stage dm_stage_roll(dm_stage player,unsigned roll){
    if(roll>=100)return DM_STAGE_INVALID;
    switch(player){
    case DM_STAGE_CHILD:return DM_STAGE_CHILD;
    case DM_STAGE_ADULT:return roll<50?DM_STAGE_CHILD:DM_STAGE_ADULT;
    case DM_STAGE_PERFECT:return roll<30?DM_STAGE_CHILD:roll<70?DM_STAGE_ADULT:DM_STAGE_PERFECT;
    default:return DM_STAGE_INVALID;
    }
}
/* Rejection sampling avoids modulo bias. Caller supplies ESP hardware RNG. */
static inline uint32_t dm_uniform(dm_rng_fn rng,uint32_t bound){
    if(bound<=1)return 0;
    const uint32_t threshold=(uint32_t)(0u-bound)%bound;
    uint32_t n;do{n=rng();}while(n<threshold);return n%bound;
}
static inline bool dm_choose_opponent(unsigned player_id,unsigned available,dm_rng_fn rng,dm_opponent *out){
    dm_stage player=dm_species_stage(player_id);
    if(!out||!rng||player==DM_STAGE_INVALID||!(available&15u))return false;
    unsigned versions[4],n=0;for(unsigned i=0;i<4;i++)if(available&(1u<<i))versions[n++]=i;
    dm_stage stage=dm_stage_roll(player,dm_uniform(rng,100));
    const unsigned first[]={3,5,12},count[]={2,7,3};
    out->stage=stage;out->version=(uint8_t)versions[dm_uniform(rng,n)];
    out->species=(uint8_t)(first[stage]+dm_uniform(rng,count[stage]));return true;
}
#endif
