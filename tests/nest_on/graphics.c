// SPDX-License-Identifier: GPL-3.0-or-later
/* Host test. Execute the same draw twice on private copies of the machine.
 * Neither pass delivers interrupts during this isolated routine test. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "nest.h"
int render_rows(tg18_t *);
static unsigned samples, indexed;
static u8 ram_ref[T18_SRAM_SIZE],ram_fast[T18_SRAM_SIZE];
static int returned(const tg18_t *m, u32 lr, u32 sp){
    return m->cpu.r[15]==(lr&~1u) && m->cpu.r[13]==sp;
}
static void check(tg18_t *m){
    const u32 *r=m->cpu.r;
    if(r[0]>r[1]||r[1]>=128||r[2]>r[3]||r[3]>=128)return;
    u8 *original=t18_sram;
    tg18_t ref=*m,fast=*m;
    memcpy(ram_ref,original,T18_SRAM_SIZE);
    memcpy(ram_fast,original,T18_SRAM_SIZE);
    t18_sram=ram_fast;
    if(!render_rows(&fast)){t18_sram=original;return;}
    while(fast.v.job==1||fast.v.job==2)assert(render_rows(&fast));
    unsigned steps=0;
    while(!returned(&fast,r[14],r[13])){
        assert(++steps<=200000);
        nest_instruction(&fast);
    }
    t18_sram=ram_ref;steps=0;
    while(!returned(&ref,r[14],r[13])){
        assert(++steps<=40000000);
        nest_instruction(&ref);
    }
    t18_sram=original;
    u32 addr=fast.v.source-NR;
    assert(addr<=T18_SRAM_SIZE-32768);
    if(memcmp(ram_fast+addr,ram_ref+addr,32768) ||
       memcmp(fast.cpu.r,ref.cpu.r,sizeof ref.cpu.r) || fast.cpu.cpsr!=ref.cpu.cpsr){
        fprintf(stderr,"draw %u differs at %08x, rows %u..%u columns %u..%u\n",
                samples+1,r[15],r[0],r[1],r[2],r[3]);
        abort();
    }
    samples++;
    indexed+=r[15]==m->v.rawStore;
}
static void summary(void){
    assert(samples);
    printf("verified %u cartridge draws (%u RGB, %u indexed)\n",samples,samples-indexed,indexed);
}
int nest_draw(tg18_t *m){
    static bool registered;
    if(!registered){atexit(summary);registered=true;}
    if(!m->v.job && samples<200)check(m);
    return render_rows(m);
}
