/* Animated GIF reader (TamaNest 2026-12-27): GIF87a/89a, global and local palettes, transparency, interlace, disposal
 * "restore to background" (others are kept as drawn). LZW as in the GIF specification. */
#include "gif_in.h"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef GIF_HOST
#define GI_ALLOC(n) calloc(1, (n))
#else
#include "esp_heap_caps.h"
#define GI_ALLOC(n) heap_caps_calloc(1, (n), MALLOC_CAP_SPIRAM)
#endif

struct GifIn {
    FILE *f;
    long first;                                   /* file position of the first block after the header */
    int W, H, ow, oh, frames;
    uint16_t avoid;
    uint16_t gpal[256], lpal[256];
    int gn;
    uint16_t *canvas;
    int16_t *colmap, *rowmap;                     /* source column / row -> output column / row, -1 = not sampled */
    int pdisp, px0, py0, pw, ph;                  /* the last frame's disposal and place */
    int disp, trans, delay;                       /* from the graphic control block for the next frame */
    int bpos, blen;
    uint8_t buf[4096];
    uint16_t prefix[4096];
    uint8_t suffix[4096], stack[4097];
};

static int rd(GifIn *g)
{
    if (g->bpos >= g->blen) {
        g->blen = (int)fread(g->buf, 1, sizeof g->buf, g->f);
        g->bpos = 0;
        if (g->blen <= 0) { g->blen = 0; return -1; }
    }
    return g->buf[g->bpos++];
}
static int rd16(GifIn *g) { const int a = rd(g), b = rd(g); return a < 0 || b < 0 ? -1 : a | b << 8; }
static void skip_blocks(GifIn *g)
{
    int n;
    while ((n = rd(g)) > 0) while (n--) if (rd(g) < 0) return;
}
static void read_pal(GifIn *g, uint16_t *pal, int n)
{
    for (int i = 0; i < n; i++) {
        const int r = rd(g), gr = rd(g), b = rd(g);
        uint16_t c = (uint16_t)(((r & 0xF8) << 8) | ((gr & 0xFC) << 3) | ((b & 0xFF) >> 3));
        pal[i] = c == g->avoid ? (uint16_t)(c ^ 0x20) : c;
    }
}
static void restart(GifIn *g)
{
    fseek(g->f, g->first, SEEK_SET);
    g->bpos = g->blen = 0;
    memset(g->canvas, 0, (size_t)g->ow * g->oh * 2);
    g->pdisp = 0; g->disp = 0; g->trans = -1; g->delay = 10; g->frames = 0;
}

GifIn *gif_in_open(const char *path, int ow, int oh, uint16_t avoid)
{
    GifIn *g = GI_ALLOC(sizeof *g);
    if (!g) return NULL;
    g->ow = ow; g->oh = oh; g->avoid = avoid;
    g->f = fopen(path, "rb");
    uint8_t hd[13];
    bool ok = g->f && fread(hd, 1, 13, g->f) == 13 && !memcmp(hd, "GIF8", 4) && (hd[4] == '7' || hd[4] == '9') && hd[5] == 'a';
    if (ok) {
        g->W = hd[6] | hd[7] << 8; g->H = hd[8] | hd[9] << 8;
        ok = g->W > 0 && g->W <= 4096 && g->H > 0 && g->H <= 4096 && ow > 0 && oh > 0;
    }
    if (ok && (hd[10] & 0x80)) { g->gn = 2 << (hd[10] & 7); read_pal(g, g->gpal, g->gn); }
    if (ok) {
        g->first = ftell(g->f) - (g->blen - g->bpos);
        g->canvas = GI_ALLOC((size_t)ow * oh * 2);
        g->colmap = GI_ALLOC((size_t)g->W * 2);
        g->rowmap = GI_ALLOC((size_t)g->H * 2);
        ok = g->canvas && g->colmap && g->rowmap;
    }
    if (!ok) { gif_in_close(g); return NULL; }
    int fw = ow, fh = oh;                         /* fit, keeping the shape */
    if ((long)g->W * oh >= (long)g->H * ow) { fh = (int)((long)g->H * ow / g->W); if (fh < 1) fh = 1; }
    else { fw = (int)((long)g->W * oh / g->H); if (fw < 1) fw = 1; }
    for (int x = 0; x < g->W; x++) g->colmap[x] = -1;
    for (int y = 0; y < g->H; y++) g->rowmap[y] = -1;
    for (int o = 0; o < fw; o++) g->colmap[(int)((2L * o + 1) * g->W / (2L * fw))] = (int16_t)((ow - fw) / 2 + o);
    for (int o = 0; o < fh; o++) g->rowmap[(int)((2L * o + 1) * g->H / (2L * fh))] = (int16_t)((oh - fh) / 2 + o);
    g->first = 13 + (g->gn ? g->gn * 3 : 0);
    restart(g);
    return g;
}

void gif_in_close(GifIn *g)
{
    if (!g) return;
    if (g->f) fclose(g->f);
    free(g->canvas); free(g->colmap); free(g->rowmap); free(g);
}

static void clear_rect(GifIn *g, int x0, int y0, int w, int h)
{
    for (int y = y0; y < y0 + h && y < g->H; y++) {
        const int r = y < 0 ? -1 : g->rowmap[y];
        if (r < 0) continue;
        for (int x = x0; x < x0 + w && x < g->W; x++) {
            const int c = x < 0 ? -1 : g->colmap[x];
            if (c >= 0) g->canvas[r * g->ow + c] = 0;
        }
    }
}

/* one image: descriptor already read up to its palette */
static int image(GifIn *g, int ix, int iy, int iw, int ih, bool inter, const uint16_t *pal, int pn)
{
    const int mcs = rd(g);
    if (mcs < 2 || mcs > 8) return -1;
    const int clear = 1 << mcs, eoi = clear + 1;
    for (int i = 0; i < clear; i++) { g->prefix[i] = 0; g->suffix[i] = (uint8_t)i; }
    int avail = clear + 2, csize = mcs + 1, cmask = (1 << csize) - 1, old = -1, first = 0;
    uint32_t datum = 0;
    int bits = 0, left = 0;
    bool ended = false;
    static const uint8_t START[4] = { 0, 4, 2, 1 }, STEP[4] = { 8, 8, 4, 2 };
    int cx = 0, row = 0, pass = 0;
    long todo = (long)iw * ih;
    for (;;) {
        while (bits < csize) {
            if (!left) {
                left = rd(g);
                if (left <= 0) { ended = left == 0; goto done; }
            }
            const int b = rd(g);
            if (b < 0) return -1;
            left--;
            datum |= (uint32_t)b << bits;
            bits += 8;
        }
        int code = (int)(datum & (uint32_t)cmask);
        datum >>= csize; bits -= csize;
        if (code == clear) { csize = mcs + 1; cmask = (1 << csize) - 1; avail = clear + 2; old = -1; continue; }
        if (code == eoi) break;
        int sp = 0;
        if (old < 0) {
            if (code >= clear) return -1;
            g->stack[sp++] = (uint8_t)code;
            old = first = code;
        } else {
            const int in = code;
            if (code >= avail) {
                if (code > avail) return -1;
                g->stack[sp++] = (uint8_t)first;
                code = old;
            }
            while (code >= clear) {
                if (sp >= 4096) return -1;
                g->stack[sp++] = g->suffix[code];
                code = g->prefix[code];
            }
            first = g->suffix[code];
            g->stack[sp++] = (uint8_t)first;
            if (avail < 4096) {
                g->prefix[avail] = (uint16_t)old; g->suffix[avail] = (uint8_t)first; avail++;
                if (!(avail & cmask) && avail < 4096) { csize++; cmask += avail; }
            }
            old = in;
        }
        while (sp > 0) {                           /* the pixels, oldest first */
            const int idx = g->stack[--sp];
            if (todo <= 0) continue;
            todo--;
            const int y = iy + row, x = ix + cx;
            if (idx != g->trans && idx < pn && x < g->W && y < g->H) {
                const int r = g->rowmap[y], c = g->colmap[x];
                if (r >= 0 && c >= 0) g->canvas[r * g->ow + c] = pal[idx];
            }
            if (++cx == iw) {
                cx = 0;
                if (!inter) row++;
                else {
                    row += STEP[pass];
                    while (row >= ih && pass < 3) row = START[++pass];
                }
            }
        }
    }
    if (left > 0) while (left--) if (rd(g) < 0) return -1;
done:
    if (!ended) skip_blocks(g);
    return 0;
}

int gif_in_next(GifIn *g, uint16_t *out, int *delay_cs)
{
    if (!g) return -1;
    for (;;) {
        const int c = rd(g);
        if (c == 0x21) {
            const int label = rd(g);
            if (label == 0xF9) {
                const int n = rd(g);
                if (n >= 4) {
                    const int pk = rd(g), d = rd16(g), t = rd(g);
                    for (int i = 4; i < n; i++) rd(g);
                    g->disp = (pk >> 2) & 7; g->trans = (pk & 1) ? t : -1; g->delay = d;
                } else if (n > 0) for (int i = 0; i < n; i++) rd(g);
                skip_blocks(g);
            } else if (label < 0) return -1;
            else skip_blocks(g);
        } else if (c == 0x2C) {
            const int ix = rd16(g), iy = rd16(g), iw = rd16(g), ih = rd16(g), pk = rd(g);
            if (ix < 0 || iy < 0 || iw <= 0 || ih <= 0 || pk < 0) return -1;
            if (g->pdisp == 2) clear_rect(g, g->px0, g->py0, g->pw, g->ph);
            const uint16_t *pal = g->gpal;
            int pn = g->gn;
            if (pk & 0x80) { pn = 2 << (pk & 7); read_pal(g, g->lpal, pn); pal = g->lpal; }
            if (image(g, ix, iy, iw, ih, (pk & 0x40) != 0, pal, pn) < 0) return -1;
            g->pdisp = g->disp; g->px0 = ix; g->py0 = iy; g->pw = iw; g->ph = ih;
            if (out) memcpy(out, g->canvas, (size_t)g->ow * g->oh * 2);
            if (delay_cs) *delay_cs = g->delay > 1 ? g->delay : 10;   /* (browsers also show 0 / 1 as 1/10 s) */
            g->disp = 0; g->trans = -1; g->delay = 10;
            g->frames++;
            return 1;
        } else {                                   /* the trailer (0x3B), the end of the file, or rubbish after it */
            if (!g->frames) return -1;
            restart(g);
            return 0;
        }
    }
}
