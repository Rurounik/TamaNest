// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "tamagezi.h"

/* English cartridge (CRC checked at load). Only edit the parked
 * interpreter. The cartridge remains the owner of its EEPROM, stage,
 * character selection and animation. */
enum { TGZ_MONEY_MAX=999999 };
typedef enum {
    TGZ_EZ_OK, TGZ_EZ_ROOM, TGZ_EZ_BUSY, TGZ_EZ_FINAL, TGZ_EZ_CARE, TGZ_EZ_WALLET
} TgzEz;

static inline TgzEz tgz_ez_ready(const Tgz *m)
{
    const TgzState *s=&m->s;
    const uint8_t *r=s->ram;
    /* $80/$81 = room, $83 = selected icon. Match the home routine's
     * guards for absent, sleeping or terminal pets and active events. */
    if (m->fault || !s->lit || s->wait || r[0x80]!=0x80 || r[0x81]!=0x80 ||
        r[0x83] || (r[0x9f]&0x20) || (r[0x98]&0x3b) || (r[0x97]&0x28) ||
        !tgz_has_pet(m)) return TGZ_EZ_ROOM;
    if ((r[0x97]&1) || (r[0xad]&2) || (r[0xae]&11) || r[0x59d])
        return TGZ_EZ_BUSY;
    return TGZ_EZ_OK;
}

static inline TgzEz tgz_ez_next(const Tgz *m)
{
    TgzEz state=tgz_ez_ready(m);
    if (state!=TGZ_EZ_OK) return state;
    const uint8_t *r=m->s.ram;
    if (r[0x457]>=4) return TGZ_EZ_FINAL;
    if ((r[0x97]&0x84) || (r[0x9b]&7) || r[0x44f]<51 || r[0x451]<51)
        return TGZ_EZ_CARE;
    return TGZ_EZ_OK;
}

static inline TgzEz tgz_ez_grow(Tgz *m)
{
    TgzEz state=tgz_ez_next(m);
    /* The same single request as bank $0b:$64b7 and the hourly check
     * at $5468. Bank 1:$62b0 consumes it, performs the transition at
     * $63e3 and reloads $049a for the new stage. No clock changes. */
    if (state==TGZ_EZ_OK) m->s.ram[0x97]|=1;
    return state;
}

static inline TgzEz tgz_ez_care(Tgz *m)
{
    TgzEz state=tgz_ez_ready(m);
    if (state!=TGZ_EZ_OK) return state;
    uint8_t *r=m->s.ram;
    /* Five bars of 51. $0450 between the meters is weather. Keep
     * birthday, growth countdown, day phase, inventory and weather. */
    r[0x44e]=r[0x44f]=r[0x451]=255;
    /* Resolve the corresponding calls and their threshold latches
     * together (bank 0, $552f..$55f4). */
    r[0x4ba]=r[0x4bc]=0;
    r[0x4e1]=r[0x4e2]=r[0x4e3]=r[0x4e4]=r[0x4e8]=0;
    r[0x97]&=~0x84;
    r[0x9b]&=~7;
    r[0x9c]&=~0x2f;
    return TGZ_EZ_OK;
}

/* Bank $0a:$7cd2 uses decimal-mode addition and subtraction. The
 * balance is six packed decimal digits, least significant pair first. */
static inline TgzEz tgz_ez_balance(const Tgz *m,uint32_t *out)
{
    TgzEz state=tgz_ez_ready(m);
    if (state!=TGZ_EZ_OK) return state;
    unsigned v=0;
    for (int i=2;i>=0;i--) {
        uint8_t b=m->s.ram[0x497+i];
        if ((b&15)>9 || (b>>4)>9) return TGZ_EZ_WALLET;
        v=v*100+(b>>4)*10+(b&15);
    }
    *out=v;
    return TGZ_EZ_OK;
}

static inline TgzEz tgz_ez_money(Tgz *m,uint32_t amount)
{
    uint32_t old;
    TgzEz state=tgz_ez_balance(m,&old);
    if (state!=TGZ_EZ_OK) return state;
    if (amount>TGZ_MONEY_MAX) return TGZ_EZ_WALLET;
    for (unsigned i=0;i<3;i++) {
        m->s.ram[0x497+i]=(uint8_t)(((amount/10%10)<<4)|(amount%10));
        amount/=100;
    }
    return TGZ_EZ_OK;
}
