/* R26. Included by t18cpu.c after the contiguous, read-only guest mapping.
 * ON reads the peer's edition flags for both GIVE and GET. Present bit 1
 * only to that one LDRB. All other reads (including checksums), the packet
 * in RAM/flash, item IDs, quantity and both saves remain guest-controlled. */
#ifndef T18GIFT_H
#define T18GIFT_H

#ifdef T18_LINK
extern int tg18_link_ir_fast(void);

enum { T18_GIFT_LDRB = 0x5cc3u }; /* Thumb LDRB r3, [r0, r3] */

static inline uint32_t t18_gift_hash(const uint8_t *p, unsigned n)
{
    uint32_t h = 2166136261u;
    for (unsigned i = 0; i < n; ++i) h = (h ^ p[i]) * 16777619u;
    return h;
}

/* Recognize the entire common ON routine, excluding its relocated literal
 * pool. No fixed PC, ROM writes, cached guest pointers or per-frame scan.
 * A changed routine or a non-contiguous mapping keeps native behavior. */
static __attribute__((noinline)) int t18_gift_site(uint32_t pc)
{
    uint32_t start = pc - 0x1au;
    if ((pc & 1u) || start - 0x20000000u >= 0x800000u) return 0;
    const uint8_t *code = mp_r(start, 0x76u);
    if (!code) return 0;
    return t18_gift_hash(code, 0x76u) == 0xe85ba8abu; /* Wonder Garden, Fairy and Magic */
}

/* A translated Sanrio farewell fills all 31 glyph slots. The first byte
 * of its terminator is zero but the second can retain stack data. The
 * layout pass sees the zero, the pagination pass keeps returning the same
 * empty page. Supply the source terminator to the latter read only.
 * The radio has already stopped. Verify the actual display buffer, source
 * resource and renderer, independently of the peer or radio state. */
enum { T18_BYE_PC = 0xf8008d0eu, T18_BYE_OP = 0x7843u };

static __attribute__((noinline)) uint32_t t18_gift_end(uint32_t base, uint32_t raw)
{
    if (base != 0xf801780au || !raw) return raw;
    const uint8_t *text = mp_r(base - 62u, 64);
    const uint8_t *src = mp_r(0x20564dfcu, 64);
    const uint8_t *code = mp_r(T18_BYE_PC - 10u, 32);
    if (!text || !src || !code || text[62] || src[62] || src[63]) return raw;
    if (t18_gift_hash(code, 32) != 0xbea5935au ||
        t18_gift_hash(text, 62) != 0x0a4da6efu || memcmp(src, text, 62)) return raw;
    return 0;
}

static inline int t18_gift_interpret(uint32_t pc, uint32_t op)
{
    return (op == T18_GIFT_LDRB && t18_gift_site(pc)) ||
           (op == T18_BYE_OP && pc == T18_BYE_PC);
}

static __attribute__((noinline)) uint32_t t18_gift_flags(uint32_t pc, uint32_t base)
{
    if (!tg18_link_ir_fast() || !t18_gift_site(pc)) return 0;
    const uint8_t *p = mp_r(base, 256);
    if (!p || memcmp(p, "TAMAGO\0", 8) != 0) return 0;
    if (p[0xff] != 6 || p[0xfb] != 0 || (p[0x4c] != 0x0e && p[0x4c] != 0x0f)) return 0;
    if (p[0x82] == 17 || p[0x82] == 18) return 0; /* native special cases */
    return 2;
}
#endif

static inline uint32_t t18_gift_page(uint32_t pc, uint32_t op, const uint32_t *r, uint32_t raw)
{
#ifdef T18_LINK
    if (__builtin_expect(pc == T18_BYE_PC && op == T18_BYE_OP, 0))
        return t18_gift_end(r[0], raw);
#else
    (void)pc; (void)op; (void)r;
#endif
    return raw;
}

static inline uint32_t t18_gift_read(uint32_t pc, uint32_t op, const uint32_t *r, uint32_t raw)
{
#ifdef T18_LINK
    if (__builtin_expect(op == T18_GIFT_LDRB && r[3] == 0xfbu && raw == 0, 0))
        return t18_gift_flags(pc, r[0]);
#else
    (void)pc; (void)op; (void)r;
#endif
    return raw;
}
#endif
