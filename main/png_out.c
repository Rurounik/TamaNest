/* SCREENSHOTS (owner 2026-12-22): a screenshot sent to a phone as a PNG, made on the fly from its BMP.
 *
 * The pictures are 128x128 game pixels drawn 4x (512x512), so whole rows repeat and every pixel repeats 4 times.
 * A tiny deflate with the fixed Huffman codes and only two kinds of match is enough: "same as the row above"
 * (distance one row) and "same as the pixel before" (distance 3). A screenshot comes out at about 10-40 KB instead
 * of 768 KB, so it reaches a phone quickly even on weak Wi-Fi. The output is cut into IDAT chunks of up to PO_CHUNK
 * bytes as it goes, so nothing has to be known in advance. Plain C, also built on the Mac for testing. */
#include "png_out.h"
#if __has_include("esp_attr.h")
#include "esp_attr.h"
#else
#define EXT_RAM_BSS_ATTR
#endif
#include <string.h>
#include <stdlib.h>

#define PO_CHUNK 4096

typedef struct {
    po_write_fn wr; void *ctx; bool ok;
    uint8_t buf[PO_CHUNK + 16]; int n;      /* compressed bytes waiting for their IDAT chunk */
    uint32_t bits; int nb;                  /* bit writer (deflate: least significant bit first) */
    uint32_t a1, a2;                        /* Adler-32 of the raw data */
} Po;

static EXT_RAM_BSS_ATTR uint32_t s_crc_t[256];   /* (PSRAM: only used while sending a screenshot) */
static void crc_init(void)
{
    if (s_crc_t[1]) return;
    for (uint32_t i = 0; i < 256; i++) {
        uint32_t c = i;
        for (int k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
        s_crc_t[i] = c;
    }
}
static uint32_t crc_upd(uint32_t c, const uint8_t *p, size_t n)
{
    while (n--) c = s_crc_t[(c ^ *p++) & 0xFF] ^ (c >> 8);
    return c;
}
static void be32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v; }

static void chunk(Po *o, const char *type, const uint8_t *d, uint32_t n)
{
    if (!o->ok) return;
    uint8_t h[8], t[4];
    be32(h, n); memcpy(h + 4, type, 4);
    uint32_t c = crc_upd(0xFFFFFFFFu, h + 4, 4);
    c = crc_upd(c, d, n) ^ 0xFFFFFFFFu;
    be32(t, c);
    if (!o->wr(o->ctx, h, 8) || (n && !o->wr(o->ctx, d, n)) || !o->wr(o->ctx, t, 4)) o->ok = false;
}
static void out_byte(Po *o, uint8_t b)
{
    o->buf[o->n++] = b;
    if (o->n >= PO_CHUNK) { chunk(o, "IDAT", o->buf, (uint32_t)o->n); o->n = 0; }
}
static void put_bits(Po *o, uint32_t v, int n)        /* n <= 16 */
{
    o->bits |= v << o->nb; o->nb += n;
    while (o->nb >= 8) { out_byte(o, (uint8_t)o->bits); o->bits >>= 8; o->nb -= 8; }
}
static void put_huff(Po *o, uint32_t code, int n)     /* Huffman codes go most significant bit first */
{
    uint32_t r = 0;
    for (int i = 0; i < n; i++) r |= ((code >> i) & 1) << (n - 1 - i);
    put_bits(o, r, n);
}
static void sym(Po *o, int s)                         /* fixed literal/length code */
{
    if (s < 144) put_huff(o, 0x30 + s, 8);
    else if (s < 256) put_huff(o, 0x190 + s - 144, 9);
    else if (s < 280) put_huff(o, s - 256, 7);
    else put_huff(o, 0xC0 + s - 280, 8);
}
static void lit(Po *o, uint8_t b) { sym(o, b); }
static void match(Po *o, int len, int dist)           /* 3 <= len <= 258, dist <= 32768 */
{
    static const uint16_t LB[29] = { 3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258 };
    static const uint8_t LE[29] = { 0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0 };
    static const uint16_t DB[30] = { 1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,
                                     4097,6145,8193,12289,16385,24577 };
    int l = 28; while (LB[l] > len) l--;
    sym(o, 257 + l);
    if (LE[l]) put_bits(o, (uint32_t)(len - LB[l]), LE[l]);
    int d = 29; while (DB[d] > dist) d--;
    put_huff(o, (uint32_t)d, 5);
    const int de = d < 4 ? 0 : (d - 2) / 2;
    if (de) put_bits(o, (uint32_t)(dist - DB[d]), de);
}
static void adler(Po *o, const uint8_t *p, int n)
{
    while (n--) { o->a1 = (o->a1 + *p++) % 65521u; o->a2 = (o->a2 + o->a1) % 65521u; }
}

bool png_out(int w, int h, po_row_fn row, po_write_fn wr, void *ctx)
{
    if (w <= 0 || h <= 0 || w > 4096) return false;
    crc_init();
    Po *o = calloc(1, sizeof *o);
    const int L = 1 + 3 * w;                          /* one raw line: filter byte + RGB */
    uint8_t *prev = calloc(1, (size_t)L), *cur = calloc(1, (size_t)L);
    bool ok = o && prev && cur && L <= 32768;
    if (ok) {
        o->wr = wr; o->ctx = ctx; o->ok = true; o->a1 = 1;
        static const uint8_t SIG[8] = { 0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A };
        if (!wr(ctx, SIG, 8)) o->ok = false;
        uint8_t ih[13];
        be32(ih, (uint32_t)w); be32(ih + 4, (uint32_t)h);
        ih[8] = 8; ih[9] = 2; ih[10] = 0; ih[11] = 0; ih[12] = 0;   /* 8 bits, RGB, deflate, no filter, not interlaced */
        chunk(o, "IHDR", ih, 13);
        out_byte(o, 0x78); out_byte(o, 0x01);         /* zlib header */
        put_bits(o, 1, 1); put_bits(o, 1, 2);         /* one final block, fixed Huffman codes */
        for (int y = 0; y < h && o->ok; y++) {
            cur[0] = 0;                                /* filter: none */
            if (!row(ctx, y, cur + 1)) { ok = false; break; }
            adler(o, cur, L);
            int i = 0;
            while (i < L) {
                /* "same as the row above": the bytes one whole line back (only from row 1) */
                int lu = 0;
                if (y) while (i + lu < L && lu < 258 && cur[i + lu] == prev[i + lu]) lu++;
                /* "same as the pixel before": 3 bytes back, inside this line */
                int lp = 0;
                if (i >= 4) while (i + lp < L && lp < 258 && cur[i + lp] == cur[i + lp - 3]) lp++;
                if (lu >= 3 && lu >= lp) { match(o, lu, L); i += lu; }
                else if (lp >= 3) { match(o, lp, 3); i += lp; }
                else lit(o, cur[i++]);
            }
            uint8_t *t = prev; prev = cur; cur = t;
        }
        if (ok) {
            sym(o, 256);                               /* end of block */
            if (o->nb) put_bits(o, 0, 8 - o->nb);
            uint8_t a[4]; be32(a, (o->a2 << 16) | o->a1);
            for (int k = 0; k < 4; k++) out_byte(o, a[k]);
            if (o->n) chunk(o, "IDAT", o->buf, (uint32_t)o->n);
            chunk(o, "IEND", NULL, 0);
            ok = o->ok;
        }
    }
    free(prev); free(cur); free(o);
    return ok;
}
