/* Accelerate only complete, taken iterations of three verified inner loops.
 * The normal CPU still handles entry, clipping, special inks, row ends and
 * interrupts. One word per cycle, including extensions and delay slots. */
static bool ps_code_ok(const uint8_t *p, unsigned n, uint32_t expected)
{
    uint32_t h=2166136261u;
    while (n--) h=(h^*p++)*16777619u;
    return h==expected;
}

static __attribute__((noinline)) void ps_draw(Emu *e, uint32_t pc,
        uint32_t *fl, int32_t *left, uint32_t *verified)
{
    uint32_t *v=e->r;
    const int32_t start=*left;
    if (!tc_ps_state || e->flash_busy || e->flash_autoselect) return;
    if (pc==0x1c64u && e->dev.ps_unit==TC_PS_STATION) {
        /* Station expands an indexed canvas into the big-endian DMA
         * buffer. The palette and both ink limits live in guest RAM. */
        if (v[1]!=219 || v[2]!=0x26f8 || v[3]!=0x100004 || v[4]!=v[14]) return;
        if (*verified!=pc) {
            if (!ps_code_ok(e->a0ram+pc,218,0x127e25dau)) return;
            *verified=pc;
        }
        const unsigned lo=e->dstram[0x1bc], hi=e->dstram[0x1bd];
        while (v[13]<219 && v[14]<TC_PS_PIXELS && *left>=26 &&
               v[12]-0x100000u<=TC_PS_SRAM-2) {
            unsigned i=tc_ps_state->ram[4+v[14]];
            int cycles;
            if (i<lo) cycles=26;
            else if (i>=hi) cycles=33;
            else if (v[0]>91) cycles=36;
            else break;
            if (*left<cycles) break;
            const uint8_t *colour=e->a0ram+0x26f8+2*i;
            uint8_t *out=tc_ps_state->ram+(v[12]-0x100000u);
            out[0]=colour[1]; out[1]=colour[0];
            v[4]=++v[14]; v[5]=i; v[7]=colour[1];
            v[10]+=2; v[12]+=2; v[13]++;
            (void)op_sub(v[13],v[1],fl);
            *left-=cycles;
        }
    } else if ((pc==0x0240c04au || pc==0x0240c182u) &&
               e->dev.ps_unit==TC_PS_DESIGNER) {
        /* Designer stores two pixels per byte. The transparent path
         * skips three instructions per zero nibble. Only read ROM,
         * never devices, an unmapped page, or writable guest SRAM. */
        const bool mask=pc==0x0240c182u;
        const unsigned si=mask?11:12, xi=mask?12:11;
        const unsigned base=e->dev.rom_base, n=e->dev.rom_size;
        if (v[mask?6:13]!=219 || v[8]-base>=n || v[14]-base>n-32u ||
            (v[14]&1) || v[si]-base>=n) return;
        if (*verified!=pc) {
            const uint8_t *block=e->rom_blk[0x40];
            if (!block || !ps_code_ok(block+(pc&65535u),mask?82:68,
                                      mask?0x3fd3236bu:0x131fb229u)) return;
            *verified=pc;
        }
        const unsigned width=f_rd8(e,v[8]);
        while (v[5]<=218 && v[xi]<253 && v[xi]+2<width && *left>=34 &&
               v[9]-0x100000u<=TC_PS_SRAM-4 && v[si]-base<n) {
            const unsigned b=f_rd8(e,v[si]), a=b&15, c=b>>4;
            int cycles=mask ? 41-3*(!a+!c) : 34;
            if (*left<cycles) break;
            uint8_t *dst=tc_ps_state->ram+(v[9]-0x100000u);
            if (!mask || a) {
                unsigned p=f_rd16(e,v[14]+2*a);
                dst[0]=p; dst[1]=p>>8;
            }
            if (!mask || c) {
                unsigned p=f_rd16(e,v[14]+2*c);
                dst[2]=p; dst[3]=p>>8;
            }
            v[4]=width; v[5]+=2; v[9]+=4; v[xi]+=2;
            v[si]=op_add(v[si],1,fl);
            *left-=cycles;
        }
    }
    if (start!=*left) tc_hle_draw2_runs++;
}
