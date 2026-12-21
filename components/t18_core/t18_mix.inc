/* Wonder Garden adapter for the M!X indexed sprite renderer.
 * Input rows are reduced by the ARM visibility rules (notably accessories
 * with bit 14 set). Compose in palette space, then apply ON colour tables.
 * Neither a row pointer nor a decoded colour survives an ARM event. */
#if defined(T18_WG_VERIFY)
#include <assert.h>
uint64_t wg_test_pixels, wg_test_special, wg_test_windows, wg_test_labels, wg_test_colours;
#endif
uint32_t t18_wg_area, t18_wg_windows;
unsigned t18_wg_accelerate;
typedef struct { uint32_t entry[64]; } wg_palette_t;

static inline unsigned wg_can_mix(void)
{
#if defined(T18_HLE_CHECK) || defined(T18_WG_REFERENCE)
    return 0;
#else
    return t18_wg_cart && hv.kind==2 && !hv.en;
#endif
}

/* Resuming at the native fill's existing instruction boundary keeps UART,
 * PWM and timer interrupts in the same order, even across a partial row. */
static inline uint32_t wg_index(arm7_t *c, const hrow_t *rw, const uint8_t *layers,
        uint32_t x,uint32_t y,uint32_t fb,uint32_t *cy,const uint16_t *hc,uint32_t first)
{
    uint32_t work=0;
    for (unsigned j=first;j<rw->n;j++) {
        const hent_t *s=rw->e+j;
        int dx=(int16_t)(x-(uint32_t)(int32_t)s->lx);
        if(dx<0) { work+=hc[K_XN]; continue; }
        if((unsigned)dx>=s->w) { work+=hc[K_XB]; continue; }
        const unsigned mode=s->m;
        /* An indirect read, rotated layer, live screen or divide mask may
         * have side effects. Resume the ON sampler before that access. */
        if (!s->p || (mode & (MSLOW|MDIV|MFB))) {
#ifdef T18_WG_VERIFY
            wg_test_special++;
#endif
            return pixel(c,rw,layers,x,y,fb,cy,hc,first);
        }
        unsigned sx=mix_sprite_x(s->w,mode,dx);
        unsigned value=mix_row_texel(s->p,sx,mode);
        work+=s->sc;
        if(!(mode&MIX_BYTES)) {
            if ((mode&MIX_FACE) && sx<=4) work+=hc[K_B10X];
            if ((sx&1) && !((mode&(MIX_FACE|MIX_CUT))==(MIX_FACE|MIX_CUT) && sx<=4))
                work+=hc[K_B4O];
        }
        if (value) {
            *cy+=work+hc[K_SH]+s->pre;
            const uint8_t *layer=layers+s->i*MIX_LAYER_BYTES;
            return mix_colour_index(mix_u16(layer+12),value);
        }
        work+=hc[K_S0];
    }
    *cy+=work+rw->tail+hc[K_NOHIT];
    return 0;
}
static inline uint32_t wg_checked_index(arm7_t *c, const hrow_t *rw,const uint8_t *layers,
        uint32_t x,uint32_t y,uint32_t fb,uint32_t *cy,const uint16_t *hc,uint32_t first)
{
#ifdef T18_WG_VERIFY
    uint32_t before=*cy;
#endif
    uint32_t v=wg_index(c,rw,layers,x,y,fb,cy,hc,first);
#ifdef T18_WG_VERIFY
    unsigned flag=hf_fb;
    hf_fb=0;
    uint32_t ref=pixel(c,rw,layers,x,y,fb,&before,hc,first);
    assert(v==ref && flag==hf_fb && *cy==before);
    wg_test_pixels++;
#endif
    return v;
}
/* Use one lookup for repeated colours, rebuilt per CPU slice. Index 0
 * is valid, hence the one-based tag. Sky gradients use the ON blend. */
static inline uint16_t wg_palette(wg_palette_t *map,const uint8_t *T,uint32_t v)
{
    uint32_t *slot=&map->entry[v&63],tag=(v+1u)<<16;
    if((*slot&0xffff0000u)!=tag)
        *slot=tag | ((uint32_t)(T[v]&248u)<<8) |
              ((uint32_t)(T[v+512]&252u)<<3) | (T[v+1024]>>3);
#ifdef T18_WG_VERIFY
    assert((uint16_t)*slot==(((T[v]>>3)<<11)|((T[512+v]>>2)<<5)|(T[1024+v]>>3)));
    wg_test_colours++;
#endif
    return (uint16_t)*slot;
}
