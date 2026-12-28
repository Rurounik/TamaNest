/* SPDX-License-Identifier: GPL-3.0-or-later
 * TamaNest R18: S1C33 native one-stage evolution, verified on real ROMs.
 * These are guest RAM addresses, never flash offsets. Unknown ROMs fail closed.
 */
#ifndef TN_EZGROW_COLOR_R18_H
#define TN_EZGROW_COLOR_R18_H
#include "tc.h"

typedef struct {
    uint32_t rv, fp, age, phase, stage, main_ret, mode_at, home_ret;
    uint8_t code_block;
    uint32_t code_fp;
    uint16_t threshold[4];
    uint8_t adult_stage;
} R18GrowProfile;

static const R18GrowProfile R18_GROW_PROFILES[] = {
    /* Plus Color v040 (Japanese + English tested): baby/child/teen/adult. */
    { 0x00c2f0ecu, 0xf15b2166u, 0x84134u, 0x840b6u, 0x84152u,
      0x00c2f1a0u, 0x4fccu, 0x00c383cau, 0x03, 0xb91635feu, { 0, 60, 1500, 4380 }, 4 },
    /* Hexagontchi v042 JP: native baby/child/teen/adult, host tested. */
    { 0x00c4215eu, 0xa7355d44u, 0x84138u, 0x840c0u, 0x84156u,
      0x00c42212u, 0x4fc0u, 0x00c4b63cu, 0x04, 0x196d7a74u, { 0, 60, 1500, 4380 }, 4 },
    /* Exact user-supplied iD L English (short dump padded with FF for host). */
    { 0x024caa72u, 0x7827443bu, 0x84234u, 0x840e2u, 0x84252u,
      0x024cab2cu, 0x4fd4u, 0x02408a68u, 0x4c, 0xd9f9daffu, { 0, 60, 1500, 2940 }, 4 },
    /* R39: iD L v050 JP (2011-01-14), distinct four-byte layout. */
    { 0x024ca8feu, 0xf7bfc54eu, 0x84230u, 0x840e2u, 0x8424eu,
      0x024ca9b8u, 0x4fd4u, 0x024088f2u, 0x4c, 0xa736a53fu, { 0, 60, 1500, 2940 }, 4 },
    /* R39: iD L 15th Japanese original. */
    { 0x024bd18au, 0xcb52f0b2u, 0x84210u, 0x840e2u, 0x84232u,
      0x024bd244u, 0x4fd4u, 0x02408bb4u, 0x4b, 0xae24c82du, { 0, 60, 1500, 2940 }, 4 },
    /* iD L 15th English. */
    { 0x024bd18au, 0xe3b1de16u, 0x84210u, 0x840e2u, 0x84232u,
      0x024bd244u, 0x4fd4u, 0x02408bb4u, 0x4b, 0xd553c58cu, { 0, 60, 1500, 2940 }, 4 },
    /* P's English. */
    { 0x024fdfe6u, 0x0add38edu, 0x12bcu, 0x1456u, 0x12deu,
      0x024fe0a0u, 0x4f3cu, 0x0240c6e6u, 0x4f, 0xa35ded28u, { 0, 60, 1500, 2940 }, 4 },
    /* TamaNest 2026-12-19: P's Japanese (same RAM and code addresses; the English patch only changes a few bytes). */
    { 0x024fdfe6u, 0xd33223e5u, 0x12bcu, 0x1456u, 0x12deu,
      0x024fe0a0u, 0x4f3cu, 0x0240c6e6u, 0x4f, 0x70442206u, { 0, 60, 1500, 2940 }, 4 },
    /* R38: 4U v001 exact owner ROM, distinct native addresses. */
    { 0x024c680au, 0xb92fcdb5u, 0x12b8u, 0x151au, 0x12eau,
      0x024c68c4u, 0x4f3cu, 0x0240b8d0u, 0x4c, 0x413c3938u, { 0, 60, 2940, 0 }, 3 },
    /* R42: Mr.Blinky 4U EN, separately verified code fingerprints. */
    { 0x024c680au, 0x9e7dae3cu, 0x12b8u, 0x151au, 0x12eau,
      0x024c68c4u, 0x4f3cu, 0x0240b8d0u, 0x4c, 0x39a9b7a8u, { 0, 60, 2940, 0 }, 3 },
    /* 4U+ exact English: baby/child/adult (there is no teen stage). */
    { 0x024f6256u, 0xdbdde4d4u, 0x11b0u, 0x1426u, 0x11e2u,
      0x024f6310u, 0x4f3cu, 0x0240b994u, 0x4f, 0x17333615u, { 0, 60, 2940, 0 }, 3 },
    /* TamaNest 2026-12-19: 4U+ English and Japanese dumps whose block 0x4f is the Japanese original. */
    { 0x024f6256u, 0xdbdde4d4u, 0x11b0u, 0x1426u, 0x11e2u,
      0x024f6310u, 0x4f3cu, 0x0240b994u, 0x4f, 0x96ca5a1du, { 0, 60, 2940, 0 }, 3 },
    { 0x024f6256u, 0xba33cfb4u, 0x11b0u, 0x1426u, 0x11e2u,
      0x024f6310u, 0x4f3cu, 0x0240b994u, 0x4f, 0x96ca5a1du, { 0, 60, 2940, 0 }, 3 },
    /* R40: fw_tg13_jp_v43_2009_10_03_iD.bin */
    { 0xc907fau, 0x6a94b958u, 0x841b4u, 0x8406eu, 0x841d2u, 0xc908b4u, 0x4fccu, 0xc079c6u, 0x9u, 0x9e0352d3u, { 0, 60, 1500, 2940 }, 4 },
    /* R40: fw_tg13_jp_v48_2010_09_17_iD_Lovely_Melody.bin */
    { 0xc939eau, 0xe85a95ddu, 0x841b4u, 0x8406eu, 0x841d2u, 0xc93aa4u, 0x4fccu, 0xc07c1au, 0x9u, 0x89cdb768u, { 0, 60, 1500, 2940 }, 4 },
    /* R40: fw_tg13_jp_v43_2010_02_25_iD.bin */
    { 0x24ca942u, 0x31e12763u, 0x84234u, 0x840e2u, 0x84252u, 0x24ca9fcu, 0x4fd4u, 0x2408934u, 0x4cu, 0x5ddc2004u, { 0, 60, 1500, 2940 }, 4 },
    /* R40: fw_tg14_jp_iDL_(Princess_Spacey_ver.).BIN */
    { 0x24c14f6u, 0xc642d1bcu, 0x84210u, 0x840e2u, 0x84232u, 0x24c15b0u, 0x4fd4u, 0x2408b7au, 0x4cu, 0x73e511cfu, { 0, 60, 1500, 2940 }, 4 },
};
static inline const R18GrowProfile *r18_grow_profile(uint32_t rv, uint32_t fp)
{
    for (unsigned i = 0; i < sizeof R18_GROW_PROFILES / sizeof R18_GROW_PROFILES[0]; ++i)
        if (R18_GROW_PROFILES[i].rv == rv && R18_GROW_PROFILES[i].fp == fp)
            return &R18_GROW_PROFILES[i];
    return NULL;
}
/* R41: identify the mounted ROM blocks, not the filename/SD metadata cache.
 * rom_src is the immutable backing image, also used when the ROM store is sparse.
 * Keep the same exact vector-block fingerprint and native code guard. */
static inline uint32_t r41_grow_hash(const uint8_t *code)
{
    uint32_t hash=2166136261u;
    if (!code) return 0;
    for (unsigned j=0;j<65536u;j++) hash=(hash^code[j])*16777619u;
    return hash;
}
static inline bool r41_grow_known_vector(uint32_t rv)
{
    for (unsigned i=0;i<sizeof R18_GROW_PROFILES/sizeof R18_GROW_PROFILES[0];i++)
        if (R18_GROW_PROFILES[i].rv==rv) return true;
    return false;
}
static inline const R18GrowProfile *r41_grow_loaded(Emu *e,uint32_t *rv,uint32_t *fp)
{
    *rv=0; *fp=0;
    if (!e || e->dev.ttbr_reset<e->dev.rom_base) return NULL;
    uint32_t off=e->dev.ttbr_reset-e->dev.rom_base;
    if ((off&0xffffu) || off>=e->dev.rom_size || (off>>16)>=128u) return NULL;
    const uint8_t *code=e->rom_src[off>>16];
    if (!code) return NULL;
    *rv=(uint32_t)code[0]|((uint32_t)code[1]<<8)|((uint32_t)code[2]<<16)|((uint32_t)code[3]<<24);
    if (!r41_grow_known_vector(*rv)) return NULL;
    *fp=r41_grow_hash(code);
    /* TamaNest 2026-12-19: two dumps can share the vector block and differ in the guarded code block (4U+ EN):
     * prefer the entry whose code block matches, else the first (its code guard then fails closed). */
    const R18GrowProfile *first=NULL;
    for (unsigned i=0;i<sizeof R18_GROW_PROFILES/sizeof R18_GROW_PROFILES[0];i++) {
        const R18GrowProfile *p=&R18_GROW_PROFILES[i];
        if (p->rv!=*rv || p->fp!=*fp) continue;
        if (!first) first=p;
        const uint8_t *cb=e->rom_src[p->code_block];
        if (cb && r41_grow_hash(cb)==p->code_fp) return p;
    }
    return first;
}
static inline uint16_t r18_grow_threshold(const R18GrowProfile *p, unsigned stage)
{
    return p && stage >= 1 && stage < p->adult_stage && stage < 4 ? p->threshold[stage] : 0;
}
static inline bool r18_grow_home(Emu *e, const R18GrowProfile *p)
{
    if (!e || !p || e->stopped || !e->lcd.disp_on || !e->lcd.sleep_out ||
        e->btn_mask || mem_read32(e,e->dev.ttbr_reset) != p->rv ||
        mem_read32(e,0x4ffcu) != p->main_ret) return false;
    /* R20: observed home return addresses plus both native scene/menu indicators.
     * Home animations may be between returns; fail closed until the stable room. */
    uint32_t ret=mem_read32(e,p->mode_at);
    switch(p->rv) {
    case 0x00c907fau:
    case 0x00c939eau:
        return ret==p->home_ret && !mem_read8(e,0x8415au) && !mem_read8(e,0x84164u) &&
            !mem_read8(e,0x8415cu) && !mem_read8(e,0x84166u);
    case 0x024ca942u:
        return (ret==p->home_ret || ret==0x024090bcu) &&
            !mem_read8(e,0x841e2u) && !mem_read8(e,0x841ecu) &&
            !mem_read8(e,0x841e4u) && !mem_read8(e,0x841eeu);
    case 0x024c14f6u:
        return (ret==p->home_ret || ret==0x02409308u) &&
            !mem_read8(e,0x841beu) && !mem_read8(e,0x841c8u) &&
            !mem_read8(e,0x841c0u) && !mem_read8(e,0x841cau);
    case 0x024ca8feu:
        return (ret==p->home_ret || ret==0x0240907au) &&
            !mem_read8(e,0x841deu) && !mem_read8(e,0x841e8u) &&
            !mem_read8(e,0x841e0u) && !mem_read8(e,0x841eau);
    case 0x024caa72u:
        return (ret==p->home_ret || ret==0x024091f0u) &&
            !mem_read8(e,0x841e2u) && !mem_read8(e,0x841ecu) &&
            !mem_read8(e,0x841e4u) && !mem_read8(e,0x841eeu);
    case 0x024bd18au:
        return (ret==p->home_ret || ret==0x0240933cu) &&
            !mem_read8(e,0x841beu) && !mem_read8(e,0x841c8u) &&
            !mem_read8(e,0x841c0u) && !mem_read8(e,0x841cau);
    case 0x024fdfe6u:
        return (ret==p->home_ret || ret==0x0240cff8u) &&
            !mem_read8(e,0x84372u) && !mem_read8(e,0x84380u) &&
            !mem_read8(e,0x84374u) && !mem_read8(e,0x84382u);
    default: break;
    }
    if (ret!=p->home_ret) return false;
    if (p->rv == 0x024c680au) {
        return mem_read8(e,0x1522u)==1 && !mem_read8(e,0x4028u) &&
               !mem_read16(e,0x4026u) && !mem_read8(e,0x0f8cu) &&
               !mem_read8(e,0x0f01u) && !mem_read8(e,0x12b5u) &&
               !mem_read8(e,0x0f94u) && !mem_read8(e,0x1534u);
    }
    if (p->adult_stage == 3) {
        /* Exact English 4U+ room predicates already used by TN4U R07. */
        return mem_read8(e,0x142eu)==1 && !mem_read8(e,0x3fd4u) &&
               !mem_read16(e,0x3fd2u) && !mem_read8(e,0x0e84u) &&
               !mem_read8(e,0x0df7u) && !mem_read8(e,0x11adu) &&
               !mem_read8(e,0x0e8cu) && !mem_read8(e,0x1440u);
    }
    /* 0/1 while awake at home, 2 while asleep (checked on all stages). */
    return mem_read8(e,0x368u)<=1;
}
/* Additional exact native code guard, evaluated only while arming. */
static inline bool r18_grow_code_ok(Emu *e,const R18GrowProfile *p)
{
    const uint8_t *code=e->rom_src[p->code_block];
    if (!code) return false;
    uint32_t hash=2166136261u;
    for (unsigned j=0;j<65536u;j++) hash=(hash^code[j])*16777619u;
    return hash==p->code_fp;
}
typedef struct {
    const R18GrowProfile *p;
    uint16_t before, threshold;
    uint8_t phase_before, from;
    bool pending_tick;
} R18GrowTxn;

static inline bool r18_grow_fire(Emu *e, const R18GrowProfile *p, unsigned stage, R18GrowTxn *t)
{
    uint16_t threshold = r18_grow_threshold(p,stage);
    if (!threshold || !t || !r18_grow_home(e,p) || mem_read8(e,p->stage)!=stage) return false;
    uint8_t phase = mem_read8(e,p->phase);
    uint16_t age = mem_read16(e,p->age);
    if (phase>=60 || age>=threshold || !r18_grow_code_ok(e,p)) return false;
    *t = (R18GrowTxn){p,age,threshold,phase,(uint8_t)stage,true};
    /* Exact native equality comparison: threshold-1, NOT threshold or zero.
     * Next normal second tick increments the native minute counter.
     * No RTC, time warp, pet ID/stage, hunger or care writes. */
    mem_write16(e,p->age,(uint16_t)(threshold-1));
    mem_write8(e,p->phase,59);
    return true;
}
/* Once the native minute was consumed, restore its original phase.
 * Never roll back a consumed evolution or modify a stage/character. */
static inline bool r18_grow_tick(Emu *e, R18GrowTxn *t)
{
    if (!t->pending_tick) return true;
    const R18GrowProfile *p=t->p;
    uint16_t age=mem_read16(e,p->age);
    uint8_t phase=mem_read8(e,p->phase);
    uint8_t stage=mem_read8(e,p->stage);
    if (stage==t->from && age<t->threshold) return false;
    if ((stage==t->from || stage==t->from+1) && age>=t->threshold && phase<60) mem_write8(e,p->phase,(uint8_t)((t->phase_before+1u+phase)%60u));
    t->pending_tick=false;
    return true;
}
/* Cancel only before the native minute, not after native evolution began. */
static inline void r18_grow_cancel_unconsumed(Emu *e, R18GrowTxn *t)
{
    if (!t->pending_tick || !t->p) return;
    if (r18_grow_tick(e,t)) return;
    const R18GrowProfile *p=t->p;
    if (mem_read8(e,p->stage)==t->from && mem_read16(e,p->age)==t->threshold-1 &&
        mem_read8(e,p->phase)==59) {
        mem_write16(e,p->age,t->before);
        mem_write8(e,p->phase,t->phase_before);
    }
    t->pending_tick=false;
}
#endif
