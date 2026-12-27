// SPDX-License-Identifier: GPL-3.0-or-later
/* The firmware programs NOR through the SRAM driver a halfword at a
 * time. The first and last calls still run on the CPU (including the
 * driver's setup, final status and return). The block transfer in
 * between uses the cartridge overlay. The calling firmware still does
 * its own read-back. Keep unrecognised drivers on the serial bus. */
static bool storage_driver(void){
    /* Code, literal pools, chip descriptor and transfer mode. The
     * per-image sector boundaries are also checked at each transfer. */
    static const u16 regions[][2]={
        {0x1394,0x13b0},{0x16c4,0x18d8},{0x1a38,0x1ae0},{0x1ed0,0x1fe8},
        {0x2288,0x2320},{0x23a4,0x2460},{0x2578,0x25e0},{0x2b90,0x2d24},
        {0x3180,0x32d8},{0x4740,0x4788},{0x47e8,0x4800},{0x902c,0x9044},
        {0x909c,0x90a0},{0xa70c,0xa710}
    };
    u32 h=2166136261u;
    for(unsigned i=0;i<sizeof regions/sizeof *regions;i++)
        for(unsigned off=regions[i][0];off<regions[i][1];off+=4)
            h=(h^word32(t18_sram+off))*16777619u;
    return h==0x26515c3cu;
}
static bool program_words(tg18_t *m,u64 end){
    arm7_t *a=&m->cpu;u32 *r=a->r;
    u32 n=r[9],done=r[5],dst=r[4],src=r[7]+dst;
    u32 sp=r[13]-NR;
    Serial *s=&m->d.serial;
    if((a->cpsr&255)!=0xf3 || !done || n>32768 || done+1>=n || done>=n ||
       r[0]||r[1]!=NR+0x47f5||r[2]!=1||r[3]||r[6]||r[12]!=0xc0150000||
       r[14]!=NR+0x4769||r[8]+done*2!=dst||r[11]+done*2!=src||
       ((dst|src)&1)||(sp&3)||sp<0x10000||sp>T18_SRAM_SIZE||
       s->selected||s->suspended||s->status||s->write||s->reply||
       s->command!=5||s->index!=2||!m->d.dirty)return false;
    u32 bytes=(n-done)*2;
    if(dst-CART>8388608-bytes||dst-src<bytes||src-dst<bytes)return false;
    if(src-CART>8388608-bytes){
        if(src-NR>T18_SRAM_SIZE-bytes||
            (src-NR<sp&&src-NR+bytes>sp-256))return false;
    }
    /* A valid operation has just returned through the normal driver.
     * Require the same permission for every remaining halfword. */
    u32 mask=word32(t18_sram+0x4774),bias=word32(t18_sram+0x4778);
    u32 hi=word32(t18_sram+0x477c);
    if(((dst&mask)+bias)>hi||(((dst+bytes-2)&mask)+bias)>hi)return false;
#ifdef NEST_SERIAL_CYCLE_TEST
    const u32 ticks=2956*m->scale; /* differential test against bit-banging */
#else
    const u32 ticks=16*m->scale;   /* one native transfer per 16-bit word */
#endif
    u32 count=(u32)(end-a->cycles)/ticks;
    if(count>n-done-1)count=n-done-1;
#ifndef NEST_SERIAL_CYCLE_TEST
    if(!count)count=1; /* issue one word, like a multi-register store */
#endif
    if(!count||!storage_driver())return false;
    u32 amount=count*2;
    if(!nest_program(dst,src,amount))return false;
    /* Maintain the driver's scratch words too, so that a snapshot in
     * the middle of a long write resumes with the last command intact. */
    u32 last=dst+amount-2;
    t18_sram_wr(sp-172,last,4);
    t18_sram_wr(sp-128,last,4);
    t18_sram_wr(sp-96,last,4);
    t18_sram_wr(sp-68,(__builtin_bswap32(last)&0xffffff00u)|2u,4);
    t18_sram_wr(sp-48,last,4);
    t18_sram_wr(sp-44,done+count-1,4);
    t18_sram_wr(sp-40,0,4);
    u32 saddr=src+amount-2;
    const u8 *data=map(saddr,2);
    t18_sram_wr(sp-12,data?word16(data):65535,2);
    r[4]+=amount;r[5]+=count;
    sum(a,n,~r[5],1,true);
    a->cycles+=count*ticks;
#ifdef NEST_SERIAL_CYCLE_TEST
    a->cycles-=(((dst&255)+amount)>>8)*7*m->scale;
#endif
    return true;
}
