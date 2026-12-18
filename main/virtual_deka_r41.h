/* SPDX-License-Identifier: GPL-3.0-or-later
 * R41 Virtual Deka: host-side simulation of Big Heart donation.
 * Only verified native inventory and wallet fields; no IR emulation or ROM patch.
 */
#ifndef TN_VIRTUAL_DEKA_R41_H
#define TN_VIRTUAL_DEKA_R41_H
#include "ezgrow_color_r18.h"
#define R41_DEKA_PRICE 1000u
typedef struct { uint32_t rv, fp, wallet, flag; uint8_t mask; } R41DekaProfile;
static const R41DekaProfile R41_DEKA_PROFILES[] = {
    {0x00c2f0ecu,0xf15b2166u,0x84138u,0x8415cu,0x01u},
    {0x00c4215eu,0xa7355d44u,0x8413cu,0x84160u,0x04u},
    /* R42: native SPECIAL inventory flags, distinct per exact firmware. */
    {0x00c907fau,0x6a94b958u,0x841b8u,0x841e6u,0x01u}, /* iD */
    {0x00c939eau,0xe85a95ddu,0x841b8u,0x841e5u,0x10u}, /* Lovely Melody */
    {0x024ca8feu,0xf7bfc54eu,0x84234u,0x842abu,0x01u}, /* iD L JP Jan */
    {0x024ca942u,0x31e12763u,0x84238u,0x842afu,0x01u}, /* iD L JP Feb */
    {0x024caa72u,0x7827443bu,0x84238u,0x842afu,0x01u}, /* iD L EN */
    {0x024bd18au,0xcb52f0b2u,0x84214u,0x8428fu,0x01u}, /* 15th JP */
    {0x024bd18au,0xe3b1de16u,0x84214u,0x8428fu,0x01u}, /* 15th EN */
    {0x024c14f6u,0xc642d1bcu,0x84214u,0x8428fu,0x01u}, /* Princess Spacy */
};
typedef enum { DEKA_UNSUPPORTED, DEKA_NOT_HOME, DEKA_BAD_STATE, DEKA_OWNED,
               DEKA_NO_FUNDS, DEKA_READY, DEKA_DONE } R41DekaResult;
static inline const R41DekaProfile *r41_deka_profile(uint32_t rv,uint32_t fp)
{
    for (unsigned i=0;i<sizeof R41_DEKA_PROFILES/sizeof R41_DEKA_PROFILES[0];++i)
        if (R41_DEKA_PROFILES[i].rv==rv && R41_DEKA_PROFILES[i].fp==fp) return &R41_DEKA_PROFILES[i];
    return NULL;
}
/* R43: same loaded-ROM identity as EZGROW; keep the code guard. */
static inline const R41DekaProfile *r43_deka_loaded(Emu *e)
{
    uint32_t rv,fp;
    const R18GrowProfile *g=r41_grow_loaded(e,&rv,&fp);
    return g && r18_grow_code_ok(e,g) ? r41_deka_profile(rv,fp) : NULL;
}
static inline R41DekaResult r41_deka_status(Emu *e,const R41DekaProfile *p,uint32_t *balance)
{
    if (!e || !p || mem_read32(e,e->dev.ttbr_reset)!=p->rv) return DEKA_UNSUPPORTED;
    const bool large=p->rv>=0x02000000u;
    const unsigned block=large?0x40u:0u;
    if (e->dev.rom_size!=(large?0x800000u:0x400000u) || !e->rom_src[block]) return DEKA_UNSUPPORTED;
    const R18GrowProfile *g=r18_grow_profile(p->rv,p->fp);
    uint32_t hash=2166136261u;
    for (unsigned i=0;i<65536u;++i) hash=(hash^e->rom_src[block][i])*16777619u;
    if (!g || hash!=p->fp || !r18_grow_code_ok(e,g)) return DEKA_UNSUPPORTED;
    if (!r18_grow_home(e,g)) return DEKA_NOT_HOME;
    unsigned stage=mem_read8(e,g->stage);
    if (stage<2 || stage>4) return DEKA_BAD_STATE;
    uint32_t v=mem_read32(e,p->wallet);
    if (balance) *balance=v;
    if (v>99999u) return DEKA_BAD_STATE;
    if (mem_read8(e,p->flag)&p->mask) return DEKA_OWNED;
    return v<R41_DEKA_PRICE?DEKA_NO_FUNDS:DEKA_READY;
}
/* Call only on the emulator owner task between guest execution chunks. */
static inline R41DekaResult r41_deka_donate(Emu *e,const R41DekaProfile *p,uint32_t *balance)
{
    uint32_t before=0;
    R41DekaResult r=r41_deka_status(e,p,&before);
    if (balance) *balance=before;
    if (r!=DEKA_READY) return r;
    uint8_t flags=mem_read8(e,p->flag);
    mem_write32(e,p->wallet,before-R41_DEKA_PRICE);
    mem_write8(e,p->flag,flags|p->mask);
    if (mem_read32(e,p->wallet)!=before-R41_DEKA_PRICE || mem_read8(e,p->flag)!=(flags|p->mask)) {
        mem_write32(e,p->wallet,before); mem_write8(e,p->flag,flags);
        return DEKA_BAD_STATE;
    }
    if (balance) *balance=before-R41_DEKA_PRICE;
    return DEKA_DONE;
}
#endif
