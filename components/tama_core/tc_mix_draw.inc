/* M!X rasterizer. These fingerprints cover the in-RAM routines, including
 * the layer table and palette addresses. Validate on the first draw after
 * boot / restore. No executable code from a game is included here. */
static uint32_t mix_direct_ret;
static __attribute__((noinline)) uint32_t mix_layout(Emu *e)   /* (TamaNest: noinline - kept out of tc_turbo, which lives in IRAM) */
{
    if (e == tc_mix_probe) return 0;
    if (mix_owner == e && mix_layer_count && e->a0ram[0x710]==3 &&
        e->a0ram[0x716]==(mix_layer_count>>6) && e->a0ram[0x7ee]==0x40 &&
        e->a0ram[0xb64]==0xc5 && e->a0ram[0xc22]==0x40) return mix_layer_count;
    mix_owner=NULL;
    mix_direct_ret=0;
    if (e->a0ram[0x710] != 3 || e->a0ram[0xc22] != 0x40) return 0;
    uint32_t h = 2166136261u;
    for (unsigned i=0x55a; i<0xc24; i++) h=(h^e->a0ram[i])*16777619u;
    switch (h) {
        case 0xfe1729acu: mix_layer_count=0x27a4; break;
        case 0x2297b3f2u: mix_layer_count=0x254c; break;
        case 0xccb71318u: mix_layer_count=0x27a8; break;
        case 0x5d985142u: mix_layer_count=0x2544; break;
        case 0xfe27f3f3u: mix_layer_count=0x2564; break;
        default: return 0;
    }
    /* Some two-colour masks invert the palette index via a division.
     * Only accelerate that case when the ROM helper matches as well. */
    h=2166136261u;
    for (unsigned i=0xf46; i<0xfc6; i++) h=(h^f_rd8(e,0x02000000u+i))*16777619u;
    mix_wrap_ok=(h==0xe4f1643cu);
    mix_owner=e;
    return mix_layer_count;
}
#include "tc_mix_raster.h"
static inline unsigned mix16(const uint8_t *p) { return mix_u16(p); }

/* Pixel lookup for the 16-bit composition buffer. Costs are guest instruction
 * words, including delay slots. Unsupported paths return to the interpreter. */
static __attribute__((noinline)) int mix_get(Emu *e, uint32_t count, int x, int y, uint32_t *out, uint32_t *cost)
{
    int n=e->a0ram[count];
    if (n>48 || (unsigned)x>=128 || (unsigned)y>=128 || e->flash_busy || e->flash_autoselect) return 0;
    if (!n) { *out=0; *cost=14; return 1; }
    unsigned c=18, alr=e->alr, ahr=e->ahr, val=0;
    for (int i=n-1; i>=0; --i,c+=5) {
        const uint8_t *l=e->a0ram+count-960+i*MIX_LAYER_BYTES;
        alr=i*20;
        uint32_t p; memcpy(&p,l,4);
        c+=10; if (!p) continue;
        unsigned f=mix16(l+14);
        c+=8; if (f&0x4000) continue;
        int dy=(int16_t)(y-mix16(l+6));
        c+=8; if (dy<0) continue;
        c+=5; if (dy>=l[9]) continue;
        int dx=(int16_t)(x-mix16(l+4));
        c+=8; if (dx<0) continue;
        c+=5; if (dx>=l[8]) continue;
        c+=6;
        if (f&0x1000) {
            val=mix16(tc_mix_ram(e)+2*(x+128*y));
            c+=9;
            goto done;
        }
        if (p-0x02000000u>=0x800000u) return 0;
        if ((f&0x2000) && (!mix_wrap_ok || f_rd8(e,p+2)!=2)) return 0;
        if (f&0x40) { int t=dx; dx=dy; dy=t; c+=3; }
        dy=mix_sprite_y(l,f,dy);
        unsigned mode=mix_sprite_flags(f,dy);
        dx=mix_sprite_x(l[8],mode,dx);
        if (f&0x20) c+=5;
        if (f&0x10) c+=5;
        unsigned stride=f_rd8(e,p), off=mix_sprite_row(l,p,0);
        c+=6+24;
        /* Cutout in the first row (in transformed sprite coordinates).
         * A skipped pixel keeps the previous multiply accumulator. */
        if (f&0x400) {
            if (dy) c+=2;
            else if (dx>4) c+=4;
            else {
                c+=9;
                if (f&0x800) {
                    c+=(f&0x8000)?0:14;
                    val=0;
                    goto lookup_end;
                }
            }
        }
        if (f&0x8000) {
            alr=dy*stride; val=mix_texel(f_rd8(e,off+alr+dx),dx,mode); c+=14;
        } else {
            alr=dy*(stride>>1);
            unsigned packed=f_rd8(e,off+alr+(dx>>1));
            val=mix_texel(packed,dx,mode);
            c+=30+(dx&1);
        }
        ahr=0;
lookup_end:
        c+=8;
        if (f&0x2000) {
            if (val>1) return 0;
            val=(~val)&1;
            c+=290;
        }
        if (!val) { c++; continue; }
        val=mix_colour_index(mix16(l+12),val);
        c+=8;
        goto done;
    }
    c+=4;
done:
    if (tc_hle_mode==1) { e->alr=alr; e->ahr=ahr; }
    *out=val; *cost=c;
    return 1;
}

/* The two callers fill the same buffer. Keep all loop variables live at
 * the branch boundary so a timer IRQ or unsupported pixel can resume here. */
static __attribute__((noinline)) void mix_fill(Emu *e, uint32_t count, uint32_t *pc, uint32_t sp, uint32_t *fl, int32_t *left)
{
    uint32_t *q=e->r;
    if (q[1]!=q[2] || sp>0x7ff8 || q[0]>127 || q[3]>127 || q[2]>=16384) return;
    unsigned end=f_rd32(e,sp+4);
    if (end>127) return;
    while (*left>0 && q[2]<16384 && q[0]<=end) {
        uint32_t pix, cost;
        if (!mix_get(e,count,q[0],q[3],&pix,&cost)) return;
        unsigned pos=q[2];
        q[1]=pos+1;
        q[2]=pos+1;
        q[6]=q[0]; q[7]=q[3];
        uint8_t *dst=tc_mix_ram(e)+2*pos;
        dst[0]=(uint8_t)pix; dst[1]=(uint8_t)(pix>>8);
        q[4]=q[0]+1; q[0]=q[4]&255; q[4]=end;
        op_sub(q[0],end,fl);
        tc_hle.calls++; tc_hle.done++;
        *left-=(int32_t)(tc_mix_boost?(cost+20)/2:cost+19);
        if (q[0]>end) { *pc+=0x26; return; }
    }
}

/* Stream ordinary palette entries through the original LCD state machine.
 * Leave special effects (including the gradient range) to the CPU. */
static __attribute__((noinline)) void mix_send(Emu *e, uint32_t *pc, uint32_t *fl, int32_t *left)
{
    uint32_t *q=e->r;
    if (q[13]!=e->dev.lcd_data_addr || e->lcd.cmd!=0x2c || e->lcd.pix_n ||
        (e->lcd.colmod&15)==5 || q[11]>q[0] || q[0]>127 || q[4]!=q[12]) return;
    const uint8_t *ram=tc_mix_ram(e);
    uint32_t hi=((e->a0ram[0xb7a]&255u)<<6) | ((mix16(e->a0ram+0xb7c)>>4)&63);
    while (*left>0 && q[12]<16384) {
        unsigned index=mix16(ram+2*q[12]);
        if (hi>=A0RAM_MAX || index>=512 || (index>=q[2] && index<e->a0ram[hi])) return;
        if (q[1]>0x7fffu-index || q[10]>0x7fffu-index || q[3]>0x7fffu-index) return;
        q[9]=index;
        q[5]=0x8000;
        q[12]++;
        e->lcd_writes+=3;
        lcd_data(e,e->a0ram[q[1]+index]);
        lcd_data(e,e->a0ram[q[10]+index]);
        lcd_data(e,e->a0ram[q[3]+index]);
        q[11]++;
        q[4]=q[12];
        op_sub(q[11],q[0],fl);
        *left-=tc_mix_boost ? (index<q[2]?14:17) : (index<q[2]?28:34);
        if (q[11]>q[0]) { *pc=0xc0c; return; }
    }
}

/* The hearts screen composites directly to the display. It never enters
 * mix_fill or mix_send. Verify this caller separately from the pixel
 * routine. The three palette bases are part of the 54-byte fingerprint.
 * Only allow it during a native M!X communication session. */
static __attribute__((noinline)) bool mix_direct_call(Emu *e,unsigned count,uint32_t ret)
{
    if (ret!=0xfaau && ret!=0xfa8u && ret!=0xd54u) return false;
    if (!tc_mix_ir_enabled(e)) return false;
    if (mix_direct_ret) return ret==mix_direct_ret;
    uint32_t expected,addr;
    switch (count) {
        case 0x27a4: addr=0xfaa; expected=0x5eed4fc6u; break;
        case 0x27a8: addr=0xfa8; expected=0x6e699d29u; break;
        case 0x2544: addr=0xd54; expected=0xf3b3918du; break;
        case 0x254c: addr=0xd54; expected=0x32723c0du; break;
        case 0x2564: addr=0xd54; expected=0x7cc32893u; break;
        default: return false;
    }
    if (ret!=addr) return false;
    uint32_t h=2166136261u;
    for (unsigned i=addr-6;i<addr+48;i++) h=(h^e->a0ram[i])*16777619u;
    if (h!=expected) return false;
    mix_direct_ret=addr;
    return true;
}

/* Enter immediately after the delayed call to get-pixel. This routine
 * completes one pixel, including the delayed branch to the next column.
 * The ordinary LCD handles the transfer and all window boundaries.
 * On any unsupported state, let the ROM do the palette lookup itself. */
static __attribute__((noinline)) void mix_direct_pixel(Emu *e,unsigned count,uint32_t *pc,uint32_t *fl,int32_t *left)
{
    uint32_t *q=e->r;
    unsigned index=q[4]&0xffffu;
    if (q[1]!=e->dev.lcd_data_addr || e->lcd.cmd!=0x2c || e->lcd.pix_n ||
        (e->lcd.colmod&15)==5 || q[6]!=q[0] || q[7]!=q[2] ||
        q[0]>q[3] || q[3]>127 || q[2]>127 || index>=512) return;
    unsigned pal=count+12;
    q[7]=pal+512;
    q[8]=pal+1024;
    q[5]=e->a0ram[q[7]+index];
    e->lcd_writes+=3;
    lcd_data(e,e->a0ram[pal+index]);
    lcd_data(e,(uint8_t)q[5]);
    lcd_data(e,e->a0ram[q[8]+index]);
    q[4]=q[0]+1;
    q[6]=q[0]=q[4]&255u;
    op_sub(q[0],q[3],fl);
    *pc=q[0]<=q[3]?*pc-6:*pc+48;
    *left-=24; /* 27 words per column, three already charged by the call */
    tc_hle.mix_direct++;
}
