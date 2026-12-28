// SPDX-License-Identifier: GPL-3.0-or-later
/* R63 NOR batching at the Wavie ARM driver entry. Keep its flash
 * controller, copy-on-write, dirty pages and XJIT invalidation. */
static bool r64_driver(void){
    /* Code, literal pools, chip descriptor and transfer mode. The
     * per-image sector boundaries are also checked at each transfer. */
    static const uint16_t regions[][2]={
        {0x1394,0x13b0},{0x16c4,0x18d8},{0x1a38,0x1ae0},{0x1ed0,0x1fe8},
        {0x2288,0x2320},{0x23a4,0x2460},{0x2578,0x25e0},{0x2b90,0x2d24},
        {0x3180,0x32d8},{0x4740,0x4788},{0x47e8,0x4800},{0x902c,0x9044},
        {0x909c,0x90a0},{0xa70c,0xa710}
    };
    uint32_t h=2166136261u;
    for(unsigned i=0;i<sizeof regions/sizeof *regions;i++)
        for(unsigned off=regions[i][0];off<regions[i][1];off+=4)
            h=(h^ld32(t18_sram+off))*16777619u;
    return h==0x26515c3cu;
}

int tg18_r64_program(void *ctx,uint32_t offset,const uint8_t *data,uint32_t n);
static __attribute__((noinline)) unsigned r64_batch(arm7_t *c,int32_t left)
{
    uint32_t *r=c->r;
    const uint32_t base=0xf8000000u, cart=0x20000000u;
    const uint32_t sp=r[13]-base,dst=r[4],src=r[7]+dst,n=r[9],done=r[5];
    /* The first ordinary call establishes the bus status. Leave the
     * last word to the original driver, including its read-back path.
     * Only the specific interrupt-masked Thumb caller may be folded. */
    if (t18_r64.radio || left<32 || t18_fp_pc!=base+0x3180 ||
        (c->cpsr&255u)!=0xd3u || r[14]!=base+0x4769u ||
        r[1]!=r[13]+4 || r[3]!=t18_fp_pc || r[6] || r[12]!=0xffa90000u ||
        r[0]!=dst || (sp&3u) || sp<0x10000 || sp>T18_SRAM_SIZE-16 ||
        n>32768u || !done || done>=n || n-done<3 ||
        r[8]+2*done!=dst || r[11]+2*done!=src || ((dst|src)&1u) ||
        ld32(t18_sram+sp+12)!=base+0x47f5u) return 0;
    uint32_t bytes=2*(n-done);
    if(dst-cart>0x800000u-bytes || dst-src<bytes || src-dst<bytes)return 0;
    if(src-cart>0x800000u-bytes && (src-base>T18_SRAM_SIZE-bytes ||
       (src-base<sp+16 && src-base+bytes>sp-256)))return 0;
    /* The hardware page wraps at 256 bytes. Never batch across a
     * page, a 64 KiB source mapping, a deadline or a permission edge. */
    unsigned count=(unsigned)left/16u;
    if(count>n-done-1)count=n-done-1;
    unsigned room=(256u-(dst&255u))/2;
    if(count>room)count=room;
    if(src-cart<0x800000u){
        room=(65536u-(src&65535u))/2;
        if(count>room)count=room;
    }
    if(count<2)return 0;
    bytes=count*2;
    uint32_t mask=ld32(t18_sram+0x4774),bias=ld32(t18_sram+0x4778);
    uint32_t hi=ld32(t18_sram+0x477c);
    if(((dst&mask)+bias)>hi||(((dst+bytes-2)&mask)+bias)>hi)return 0;
    const uint8_t *data=tf_rd(src,bytes);
    if(!data || memcmp(t18_sram+sp+4,data,2)!=0 || !r64_driver())return 0;
    if(!tg18_r64_program(c->ctx,dst-cart,data,bytes))return 0;
    /* Leave the CPU at the normal BX return for the final call of this
     * group. The caller executes the remaining loop test itself. */
    memcpy(t18_sram+sp+4,data+bytes-2,2);
    r[4]+=bytes-2;
    r[5]+=count-1;
    t18_r64.batches++;
    t18_r64.words+=count;
    t18_fp_calls+=count-1;
    return 16u*count;
}
