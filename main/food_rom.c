/* Status-bar food icons read from the player's own ROM (2026-12-21). See food_rom.h.
 * Tables: checksums (FNV-1a over a picture's bytes) and positions only, made on the Mac from the owner's ROMs
 * (Plus Color EN/JP, Hexagontchi EN/JP, iD, iD Lovely Melody, iD L EN/JP/15th/Princess Spacy, P's EN/JP,
 * 4U, 4U+ EN/JP). Every version of a toy keeps the same icons; the iD L editions have redrawn rice. */
#include "food_rom.h"
#include <string.h>

typedef struct { uint8_t n, w, h; int8_t dx, dy; uint8_t under; uint32_t hash[4]; const char *name; } FoodSet;
typedef struct { uint32_t hash; uint8_t h, x, y; } FoodBg;    /* the status screen's 128-wide background: checksum of the
                                                                 * empty slot's 16x16 colours at x, y (the rest has text) */

static const FoodSet FOOD_SETS[] = {
    { 4, 16, 16, 0, 0, 0,  { 0x061c65be, 0xee51e3d5, 0x01ba2b40, 0x758f7e2b }, "Plus Color bowls" },   /* also Hexagontchi, iD, Lovely Melody */
    { 4, 16, 16, 0, 0, 0,  { 0x6063fd40, 0x69c0c391, 0xdd04d837, 0x02b30b06 }, "iD L bowls" },
    { 4, 16, 16, 0, 0, 0,  { 0xefccf66d, 0x272cdf57, 0x040d41b3, 0xbb3e20ae }, "iD L edition bowls" },   /* 15th Anniversary, Princess Spacy */
    { 4, 16, 16, 0, -1, 1, { 0x7fbff200, 0x240f0f9c, 0x51105eda, 0xb2797026 }, "P's rice balls" },
    { 1, 12, 12, 2, 1, 1,  { 0xf92dae62 }, "4U rice ball" },                                            /* 4U, 4U+ */
};
static const FoodBg FOOD_BGS[] = {
    { 0x50f32035, 72, 98, 5 },    /* Plus Color, Hexagontchi (EN and JP) */
    { 0x50f32035, 72, 102, 4 },   /* iD, iD Lovely Melody, iD L (EN, JP, 15th, Princess Spacy), P's (EN, JP) */
    { 0x8bf22369, 72, 108, 4 },   /* 4U, 4U+ (EN, JP) */
    { 0xa108a860, 128, 94, 42 },  /* Meets, On, Some (all nine, English patches too): the green rice ball painted in the status
                                   * screen's 128x128 background (the game draws its white balls over it) */
};
#define NSETS (int)(sizeof FOOD_SETS / sizeof FOOD_SETS[0])
#define NBGS  (int)(sizeof FOOD_BGS / sizeof FOOD_BGS[0])

static const uint8_t *const *s_blk;
static uint32_t s_size;
static inline uint8_t rd(uint32_t o)
{
    if (o >= s_size) return 0xFF;
    const uint8_t *p = s_blk[o >> 16];
    return p ? p[o & 0xFFFF] : 0xFF;
}
static uint32_t img_size(uint32_t o)
{
    uint32_t w = rd(o), h = rd(o + 1), n = rd(o + 2) | rd(o + 3) << 8;
    return 6 + 2 * n + (n > 16 ? w * h : h * ((w + 1) / 2));
}
static uint32_t img_hash(uint32_t o)
{
    uint32_t sz = img_size(o), h = 0x811c9dc5u;
    const uint8_t *p = s_blk[o >> 16];
    if (p && (o & 0xFFFF) + sz <= 0x10000) { p += o & 0xFFFF; for (uint32_t i = 0; i < sz; i++) h = (h ^ p[i]) * 0x01000193u; }
    else for (uint32_t i = 0; i < sz; i++) h = (h ^ rd(o + i)) * 0x01000193u;
    return h;
}
/* colour i of the picture at o, as shown (the games' colours are stored with red and blue the other way round) */
static uint16_t img_col(uint32_t o, uint32_t i)
{
    uint16_t c = (uint16_t)(rd(o + 6 + 2 * i) << 8 | rd(o + 7 + 2 * i));
    c = (uint16_t)(((c & 31) << 11) | (c & 0x7E0) | (c >> 11));
    return c ? c : 1;                                          /* 0 means see-through here */
}
static uint16_t img_px(uint32_t o, int x, int y)
{
    uint32_t w = rd(o), n = rd(o + 2) | rd(o + 3) << 8, p = o + 6 + 2 * n, v;
    if (n > 16) v = rd(p + (uint32_t)y * w + (uint32_t)x);
    else { uint8_t b = rd(p + (uint32_t)y * ((w + 1) / 2) + (uint32_t)(x >> 1)); v = (x & 1) ? b >> 4 : b & 15; }
    return (v && v < n) ? img_col(o, v) : 0;
}

/* checksum of the colours of the 16x16 area at x, y (the area must lie inside the picture) */
static uint32_t area_hash(uint32_t o, int x0, int y0)
{
    uint32_t h = 0x811c9dc5u;
    for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) {
        uint16_t c = img_px(o, x0 + x, y0 + y);
        h = (h ^ (c & 0xFF)) * 0x01000193u; h = (h ^ (c >> 8)) * 0x01000193u;
    }
    return h;
}
#ifdef FOOD_ROM_HOST
uint32_t food_area_hash(const uint8_t *const *blk, uint32_t size, uint32_t o, int x, int y) { s_blk = blk; s_size = size; return area_hash(o, x, y); }
#endif

/* make the colour `bg` see-through where it touches the edge (the white box round a bowl, the status box) */
static void edge_clear(uint16_t a[16][16], uint16_t bg)
{
    uint8_t q[256 * 2];
    int qh = 0, qt = 0;
    for (int i = 0; i < 16; i++) {
        const int e[4][2] = { { i, 0 }, { i, 15 }, { 0, i }, { 15, i } };
        for (int k = 0; k < 4; k++) if (a[e[k][1]][e[k][0]] == bg) { a[e[k][1]][e[k][0]] = 0; q[qt++] = (uint8_t)e[k][0]; q[qt++] = (uint8_t)e[k][1]; }
    }
    while (qh < qt) {
        int x = q[qh++], y = q[qh++];
        const int d[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
        for (int k = 0; k < 4; k++) {
            int nx = x + d[k][0], ny = y + d[k][1];
            if (nx < 0 || ny < 0 || nx > 15 || ny > 15 || a[ny][nx] != bg || qt >= (int)sizeof q - 1) continue;
            a[ny][nx] = 0; q[qt++] = (uint8_t)nx; q[qt++] = (uint8_t)ny;
        }
    }
}
/* (2026-12-21) the bowls are cut from the status screen where they sit on the empty circle: a 1-pixel rim of the circle's
 * shading (dark top-left, light bottom-right) stayed round them and made them look lopsided. Pixels in one of the circle's
 * colours that touch the outside (the border or a see-through pixel reached from it) are cleared, working inwards. */
static void rim_clear(uint16_t a[16][16], const uint16_t *set, int ns)
{
    uint8_t seen[16][16] = {{0}}, q[256 * 2];
    int qh = 0, qt = 0;
    for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++)
        if ((x == 0 || y == 0 || x == 15 || y == 15) && !seen[y][x]) { seen[y][x] = 1; q[qt++] = (uint8_t)x; q[qt++] = (uint8_t)y; }
    while (qh < qt) {
        const int x = q[qh++], y = q[qh++];
        bool go = a[y][x] == 0;
        if (!go) for (int i = 0; i < ns; i++) if (a[y][x] == set[i]) { a[y][x] = 0; go = true; break; }
        if (!go) continue;                                   /* the icon's own outline: stop here */
        const int d[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
        for (int k = 0; k < 4; k++) {
            const int nx = x + d[k][0], ny = y + d[k][1];
            if (nx < 0 || ny < 0 || nx > 15 || ny > 15 || seen[ny][nx] || qt >= (int)sizeof q - 1) continue;
            seen[ny][nx] = 1; q[qt++] = (uint8_t)nx; q[qt++] = (uint8_t)ny;
        }
    }
}
/* keep only the shape that holds the middle (the neighbouring slots' edges are cut away) */
static void keep_middle(uint16_t a[16][16])
{
    uint8_t seen[16][16], q[256 * 2];
    memset(seen, 0, sizeof seen);
    int sx = -1, sy = -1, best = 1000;
    for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++)
        if (a[y][x]) { int dd = (x - 8) * (x - 8) + (y - 8) * (y - 8); if (dd < best) { best = dd; sx = x; sy = y; } }
    if (sx < 0) return;
    int qh = 0, qt = 0;
    seen[sy][sx] = 1; q[qt++] = (uint8_t)sx; q[qt++] = (uint8_t)sy;
    while (qh < qt) {
        int x = q[qh++], y = q[qh++];
        for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) {
            int nx = x + dx, ny = y + dy;
            if (nx < 0 || ny < 0 || nx > 15 || ny > 15 || seen[ny][nx] || !a[ny][nx]) continue;
            seen[ny][nx] = 1; q[qt++] = (uint8_t)nx; q[qt++] = (uint8_t)ny;
        }
    }
    for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) if (!seen[y][x]) a[y][x] = 0;
}

bool food_rom_find(const uint8_t *const *blk, uint32_t size, FoodRom *out)
{
    memset(out, 0, sizeof *out);
    s_blk = blk; s_size = size;
    int32_t got[NSETS][4];
    int32_t bg = -1; int bgi = -1;
    for (int s = 0; s < NSETS; s++) for (int k = 0; k < 4; k++) got[s][k] = -1;
    /* every picture starts w, h, n, 0, 01 ff 07 e0: look for the 01 ff 07 e0 */
    for (uint32_t b = 0; b < 128 && (b << 16) < size; b++) {
        const uint8_t *p = blk[b];
        if (!p) continue;
        const uint8_t *q = p, *end = p + 0x10000;
        while ((q = memchr(q, 0x01, (size_t)(end - q))) != NULL) {
            uint32_t m = (b << 16) + (uint32_t)(q - p);
            q++;
            if (m < 4 || rd(m + 1) != 0xFF || rd(m + 2) != 0x07 || rd(m + 3) != 0xE0) continue;
            uint32_t o = m - 4;
            uint8_t w = rd(o), h = rd(o + 1);
            if (w == 128 && bg < 0) {
                for (int i = 0; i < NBGS; i++) if (FOOD_BGS[i].h == h && area_hash(o, FOOD_BGS[i].x, FOOD_BGS[i].y) == FOOD_BGS[i].hash) { bg = (int32_t)o; bgi = i; break; }
                continue;
            }
            uint32_t hh = 0; bool hashed = false;
            for (int s = 0; s < NSETS; s++) {
                if (FOOD_SETS[s].w != w || FOOD_SETS[s].h != h) continue;
                if (!hashed) { hh = img_hash(o); hashed = true; }
                for (int k = 0; k < FOOD_SETS[s].n; k++) if (got[s][k] < 0 && FOOD_SETS[s].hash[k] == hh) got[s][k] = (int32_t)o;
            }
        }
    }
    int set = -1;
    for (int s = 0; s < NSETS && set < 0; s++) {
        int k = 0;
        while (k < FOOD_SETS[s].n && got[s][k] >= 0) k++;
        if (k == FOOD_SETS[s].n) set = s;
    }
    if (set >= 0) {
        const FoodSet *fs = &FOOD_SETS[set];
        for (int k = 0; k < fs->n; k++) {
            uint32_t o = (uint32_t)got[set][k];
            for (int y = 0; y < fs->h; y++) for (int x = 0; x < fs->w; x++) {
                int X = x + fs->dx, Y = y + fs->dy;
                if (X >= 0 && Y >= 0 && X < 16 && Y < 16) out->ic[k][Y][X] = img_px(o, x, y);
            }
            edge_clear(out->ic[k], 0xFFFF);                     /* the white box round the bowls */
        }
        out->n = fs->n; out->under = fs->under; out->name = fs->name;
    }
    if (bg >= 0) {
        const FoodBg *fb = &FOOD_BGS[bgi];
        for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++)
            out->empty[y][x] = (fb->x + x < 128 && fb->y + y < fb->h) ? img_px((uint32_t)bg, fb->x + x, fb->y + y) : 0;
        /* the status box's colour = the most common edge colour */
        uint16_t c[64]; int cn[64], nc = 0;
        for (int i = 0; i < 16; i++) {
            const uint16_t e4[4] = { out->empty[0][i], out->empty[15][i], out->empty[i][0], out->empty[i][15] };
            for (int k = 0; k < 4; k++) {
                int j = 0; while (j < nc && c[j] != e4[k]) j++;
                if (j == nc && nc < 64) { c[nc] = e4[k]; cn[nc++] = 0; }
                if (j < nc) cn[j]++;
            }
        }
        int bj = 0; for (int j = 1; j < nc; j++) if (cn[j] > cn[bj]) bj = j;
        if (nc && c[bj]) edge_clear(out->empty, c[bj]);
        keep_middle(out->empty);
        out->empty_ok = true;
        uint16_t set[16]; int ns = 0;                       /* the circle's colours */
        for (int i = 0; i < 256 && ns < 16; i++) {
            const uint16_t v = out->empty[i / 16][i % 16];
            int j = 0; while (j < ns && set[j] != v) j++;
            if (v && j == ns) set[ns++] = v;
        }
        for (int k = 0; k < out->n; k++) rim_clear(out->ic[k], set, ns);
    }
    return out->n > 0;
}
