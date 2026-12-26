// SPDX-License-Identifier: GPL-3.0-or-later
/* Short, side-effect-equivalent blocks for the EN cartridge's idle
 * polling loops. Never cross an interrupt, FIFO or caller deadline.
 * In particular, let the ROM handle any pending care or clock event. */
static int room_step(Tgz *m)
{
    uint8_t *r=m->s.ram;
    if (PC==0x600) {
        /* RAM trampoline. The bank and target are rewritten at runtime.
         * Validate every other byte before emulating both bank pushes. */
        if (S<4 || !block_fits(m,28) ||
            memcmp(r+0x600,"\xa5\x32\x48\xa5\x33\x48\xa9",7) ||
            memcmp(r+0x608,"\x85\x32\xa9",3) ||
            memcmp(r+0x60c,"\x85\x33\x20",3)) return 0;
        push(m,r[0x32]);
        push(m,r[0x33]);
        r[0x32]=r[0x607];
        r[0x33]=A=nz(m,r[0x60b]);
        push16(m,0x610);
        PC=pair(r+0x60f);
        return 28;
    }
    if (PC==0x611) {
        if (S>251 || !block_fits(m,20) ||
            memcmp(r+0x611,"\x68\x85\x33\x68\x85\x32\x60",7)) return 0;
        r[0x33]=pop(m);
        r[0x32]=A=nz(m,pop(m));
        PC=pop16(m)+1;
        return 20;
    }
    if (r[0x32] || S<2) return 0;
    if (PC==0x546b) {
        /* Six consecutive no-change checks. The last JSR leaves its
         * return address in stack RAM even though SP is unchanged. */
        if (!block_fits(m,170) || (r[0x9f]&32) || (r[0x9c]&0x6f) ||
            r[0x4ba]>=250 || r[0x4e2]>=250 || r[0x44f]<51 ||
            r[0x451]<51 || r[0x4e1]>=250 || r[0x4e3]>=250 ||
            r[0x4e8]>=250) return 0;
        r[256+S]=0x54;
        r[255+S]=0x7f;
        A=r[0x4e8];
        compare(m,A,250);
        PC=0x5480;
        return 170;
    }
    if (PC==0x4c74) {
        if (!block_fits(m,61) || r[0x5f5] || r[0x5f4] ||
            (r[0x9f]&32) || (r[0x92]&14)) return 0;
        r[256+S]=0x4c;
        r[255+S]=0x79;
        A=nz(m,0);
        PC=0x4c7a;
        return 61;
    }
    /* Set up the divider or the random-number helper. The latter
     * always executes in the cartridge, including during minigames. */
    bool div=PC==0x548d;
    int cost=div?48:30;
    if (!block_fits(m,cost)) return 0;
    if (div) {
        r[0xf8]=r[0x44e];
        r[0xf9]=0;
        r[0xfa]=51;
    }
    r[0x60f]=div?0x24:0xb7;
    r[0x610]=0x7b;
    r[0x607]=10;
    r[0x60b]=A=nz(m,0);
    push16(m,div?0x54b1:0x4c73);
    PC=0x600;
    return cost;
}
