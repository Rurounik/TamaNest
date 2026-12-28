#ifndef TN_DM_CROSS_SPRITE_H
#define TN_DM_CROSS_SPRITE_H
/* Native stock sprite subroutine output only. No host battle simulation,
 * ROM edits, timers, audio or save layout changes. */
#include "epson6200.h"
#define DM_SPRITE_BASE 0x180u
#define DM_SPRITE_BYTES 128u
static const uint16_t dm_sprite_entry[4]={0x1230,0x1230,0x1230,0x1237};
typedef struct {
    uint16_t entry,swap_pc;
    uint8_t player_id,entry_sp,pose;
    bool configured,engaged,swapped,pending,failed,cache_valid;
    uint8_t input[DM_SPRITE_BYTES],output[DM_SPRITE_BYTES];
    uint32_t draws,failures;
} dm_cross_sprite;
/* Inspect only the native drawing entry and role-swap opcode. No ROM hash,
 * no restrictions on loading MODs. Stock games without the enhanced role-swap
 * routine keep their original battle animation. */
static inline unsigned dm_sprite_word(const uint8_t *rom,unsigned bytes,unsigned pc){
    return rom&&pc<bytes/2u?((unsigned)rom[pc*2u]<<8)|rom[pc*2u+1u]:0xffffu;
}
static inline bool dm_sprite_configure(dm_cross_sprite *v,const ep_cpu *c,unsigned version){
    memset(v,0,sizeof *v);
    if(version>=4)return false;
    unsigned entry=dm_sprite_entry[version],swap=version==0?0x0dfcu:0x2103u;
    if(dm_sprite_word(c->rom,c->rom_size,entry)!=0xfabu||dm_sprite_word(c->rom,c->rom_size,swap)!=0xf8bu)return false;
    v->entry=(uint16_t)entry;v->swap_pc=(uint16_t)swap;v->configured=true;return true;
}
/* Isolated leaf routine: no timer, hardware, keys or guest writes. The original work buffer is copied because some poses copy existing pixels. All four
 * original ROMs were audited for all IDs and 16 pose codes. */
static bool dm_sprite_extract(const uint8_t *rom,unsigned size,unsigned version,unsigned id,unsigned pose,const uint8_t in[DM_SPRITE_BYTES],uint8_t out[DM_SPRITE_BYTES]){
    if(!rom||version>=4||id<3||id>14||pose>=16||dm_sprite_word(rom,size,dm_sprite_entry[version])!=0xfabu)return false;
    ep_state s={0};s.pc=s.npc=dm_sprite_entry[version];s.x=0x100;s.ram[11]=(uint8_t)id;s.ram[12]=(uint8_t)pose;s.sp=0xf7;
    ep_pushpc(&s,0x1ff0);memcpy(s.ram+DM_SPRITE_BASE,in,DM_SPRITE_BYTES);
    for(unsigned k=0;k<512;k++){
        if(s.pc>=8192||s.pc>=size/2u||s.illegal)return false;
        if(s.pc==0x1ff0){if(s.sp!=0xf7)return false;for(unsigned i=0;i<DM_SPRITE_BYTES;i++)if(s.ram[DM_SPRITE_BASE+i]>15)return false;memcpy(out,s.ram+DM_SPRITE_BASE,DM_SPRITE_BYTES);return true;}
        unsigned op=((unsigned)rom[s.pc*2u]<<8)|rom[s.pc*2u+1];s.delay=0;ep_exec(&s,op);
    }
    return false;
}
static inline void dm_sprite_begin(dm_cross_sprite *v,unsigned player_id){
    v->player_id=(uint8_t)player_id;v->engaged=v->configured;v->swapped=v->pending=v->failed=v->cache_valid=false;
}
/* The only write to the player's state is the native graphical work buffer
 * at completion of its own sprite loader. Its CPU still executes every opcode
 * and the ROM continues positioning, mirroring and animating these pixels. */
static inline void dm_sprite_step(dm_cross_sprite *v,ep_cpu *c,const uint8_t *rom,unsigned size,unsigned version,unsigned id,bool success){
    ep_state *s=&c->s;
    if(!v->engaged||!success||v->failed){ep_step(c);return;}
    if(s->ram[9]!=5||s->ram[10]<3){v->engaged=v->pending=v->swapped=false;ep_step(c);return;}
    const unsigned pc=s->pc;
    if(!v->pending&&pc!=v->swap_pc&&(!v->swapped||pc!=v->entry)){ep_step(c);return;}
    const unsigned op=pc<c->rom_size/2u?((unsigned)c->rom[pc*2u]<<8)|c->rom[pc*2u+1]:0xfff;
    const bool swap=pc==v->swap_pc&&op==0xf8b&&!s->halt;
    if(!s->halt&&v->swapped&&!v->pending&&pc==v->entry&&s->x==0x100&&s->ram[11]==id&&s->ram[4]==v->player_id){
        unsigned pose=s->ram[12]&15u;
        if(!v->cache_valid||v->pose!=pose||memcmp(v->input,s->ram+DM_SPRITE_BASE,DM_SPRITE_BYTES)){
            memcpy(v->input,s->ram+DM_SPRITE_BASE,DM_SPRITE_BYTES);
            v->cache_valid=dm_sprite_extract(rom,size,version,id,pose,v->input,v->output);v->pose=(uint8_t)pose;
        }
        if(v->cache_valid){
            v->entry_sp=s->sp;v->pending=true;
        }else{v->failed=true;v->failures++;}
    }
    const bool finish=v->pending&&!s->halt&&s->sp==v->entry_sp&&((op>>8)==1||op==0xfdf||op==0xfde);
    ep_step(c);
    if(finish){memcpy(s->ram+DM_SPRITE_BASE,v->output,DM_SPRITE_BYTES);v->pending=false;v->draws++;}
    if(swap){
        v->swapped=!v->swapped;
        unsigned want_self=v->swapped?id:v->player_id,want_other=v->swapped?v->player_id:id;
        if(s->ram[11]!=want_self||s->ram[4]!=want_other){v->failed=true;v->pending=false;v->failures++;}
    }
}
#endif
