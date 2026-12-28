/* M!X indexed sprite decoder. The S1C33 and the Wonder Garden adapter
 * use the same 20-byte records and low-nibble-first texels. Keep addresses,
 * guest timing, visibility and palette conversion with each machine. */
#ifndef TC_MIX_RASTER_H
#define TC_MIX_RASTER_H
#include <stdint.h>
enum { MIX_LAYER_BYTES=20, MIX_BYTES=1, MIX_FLIP=2, MIX_FACE=4, MIX_CUT=8 };

static inline unsigned mix_u16(const uint8_t *p) { return p[0] | (unsigned)p[1]<<8; }
static inline unsigned mix_sprite_flags(unsigned f, unsigned y)
{
    return (f&0x8000 ? MIX_BYTES:0) | (f&16 ? MIX_FLIP:0) |
           ((f&0x400) && !y ? MIX_FACE:0) | (f&0x800 ? MIX_CUT:0);
}
static inline unsigned mix_sprite_y(const uint8_t *l, unsigned f, unsigned dy)
{
    return f&32 ? (l[9]-1u-dy)&255u : dy;
}
static inline unsigned mix_sprite_x(unsigned w, unsigned mode, unsigned dx)
{
    return mode&MIX_FLIP ? (w-1u-dx)&255u : dx;
}
static inline unsigned mix_sprite_row(const uint8_t *l, unsigned base, unsigned step)
{
    return base+6+mix_u16(l+16)+step;
}
static inline unsigned mix_packed(unsigned b,unsigned x)
{
    return (b>>((x&1)<<2))&15;
}
static inline unsigned mix_texel(unsigned b, unsigned x, unsigned mode)
{
    if ((mode & (MIX_FACE|MIX_CUT))==(MIX_FACE|MIX_CUT) && x<=4) return 0;
    return mode&MIX_BYTES ? b : mix_packed(b,x);
}
/* A transparent texel leaves the next layer visible, even with a nonzero
 * palette base. Test visibility before applying the palette offset. */
static inline unsigned mix_colour_index(unsigned pal, unsigned texel)
{
    return (pal+texel)&65535u;
}
static inline unsigned mix_row_texel(const uint8_t *row,unsigned sx,unsigned mode)
{
    return mix_texel(row[mode&MIX_BYTES ? sx : sx>>1],sx,mode);
}
#endif
