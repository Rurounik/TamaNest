/* Indexed M!X composition for the two verified TG18 layer formats.
 * All pointers, palette tags and spans are valid for this fill slice only.
 * Wonder Garden input, page timing and sound are still cartridge-specific. */
uint32_t t18_fill_area;
unsigned t18_wg_accelerate;
typedef struct { uint32_t entry[64]; } mix_palette_t;
#if defined(T18_WG_VERIFY)
#include <assert.h>
uint64_t wg_test_pixels, wg_test_windows, wg_test_labels, wg_test_colours;
#endif
static inline unsigned t18_can_mix(void)
{
#if defined(T18_HLE_CHECK) || defined(T18_WG_REFERENCE)
    return 0;
#else
    /* t18_hle_find has already matched the fill, sampler and table layout. */
    return hv.kind==1 || hv.kind==2;
#endif
}

static inline int mix_disjoint(uint32_t fb, uint32_t base, uint32_t len)
{
    return base >= fb ? base-fb >= 32768u : fb-base >= len;
}

/* One lookup for repeated RGB565 colours. Index zero is valid. */
static inline uint16_t mix_rgb565(mix_palette_t *map,const uint8_t *T,uint32_t v)
{
    uint32_t *slot=&map->entry[v&63],tag=(v+1u)<<16;
    if((*slot&0xffff0000u)!=tag)
        *slot=tag | ((uint32_t)(T[v]&248u)<<8) |
              ((uint32_t)(T[v+512]&252u)<<3) | (T[v+1024]>>3);
#ifdef T18_WG_VERIFY
    assert(v<512 && (uint16_t)*slot==(((T[v]>>3)<<11)|((T[512+v]>>2)<<5)|(T[1024+v]>>3)));
    wg_test_colours++;
#endif
    return (uint16_t)*slot;
}
