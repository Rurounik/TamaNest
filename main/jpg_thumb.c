/* Small JPEG pictures (2026-12-18): the previews at the front of DLC files (most DLC files are a 24..128 pixel JPEG
 * of the item with the item's record after it). Decoded with TJpgDec by ChaN, which is in the ESP32-S3's ROM. */
#include "jpg_thumb.h"
#include <string.h>
#include "esp_heap_caps.h"
#include "esp32s3/rom/tjpgd.h"

typedef struct { const uint8_t *p; size_t n, at; uint16_t *out; int ow, oh; } JpgCtx;

static UINT jpg_in(JDEC *jd, BYTE *buf, UINT n)
{
    JpgCtx *c = jd->device;
    if (c->at + n > c->n) n = (UINT)(c->n - c->at);
    if (buf) memcpy(buf, c->p + c->at, n);
    c->at += n;
    return n;
}
static UINT jpg_out(JDEC *jd, void *bmp, JRECT *r)       /* RGB888 rectangles -> RGB565 picture */
{
    JpgCtx *c = jd->device;
    const uint8_t *s = bmp;
    for (int y = r->top; y <= r->bottom; y++)
        for (int x = r->left; x <= r->right; x++, s += 3)
            if (x < c->ow && y < c->oh)
                c->out[y * c->ow + x] = (uint16_t)(((s[0] & 0xF8) << 8) | ((s[1] & 0xFC) << 3) | (s[2] >> 3));
    return 1;
}

bool jpg_thumb(const uint8_t *data, size_t n, uint16_t *out, int maxw, int maxh, int *w, int *h)
{
    if (n < 4 || data[0] != 0xFF || data[1] != 0xD8) return false;
    enum { POOL = 3100 };
    void *pool = heap_caps_malloc(POOL, MALLOC_CAP_SPIRAM);
    JDEC *jd = heap_caps_malloc(sizeof(JDEC), MALLOC_CAP_SPIRAM);
    bool ok = false;
    if (pool && jd) {
        JpgCtx c = { data, n, 0, out, 0, 0 };
        if (jd_prepare(jd, jpg_in, pool, POOL, &c) == JDR_OK) {
            int sc = 0;                                  /* 1/1, 1/2, 1/4, 1/8 until it fits */
            while (sc < 3 && ((int)(jd->width >> sc) > maxw || (int)(jd->height >> sc) > maxh)) sc++;
            c.ow = (int)((jd->width + (1u << sc) - 1) >> sc); c.oh = (int)((jd->height + (1u << sc) - 1) >> sc);
            if (c.ow > maxw) c.ow = maxw;
            if (c.oh > maxh) c.oh = maxh;
            if (c.ow > 0 && c.oh > 0 && jd_decomp(jd, jpg_out, (BYTE)sc) == JDR_OK) { *w = c.ow; *h = c.oh; ok = true; }
        }
    }
    heap_caps_free(pool); heap_caps_free(jd);
    return ok;
}
