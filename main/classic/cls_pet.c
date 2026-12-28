/* The pet's picture for the CLASSIC TMGC list and loading screen (2026-12-15).
 *
 * The colour games cut their pet out of the game's sprite layers; the classics have only a dot matrix. On the home
 * screen the pet walks about while everything else stays put (poop, the clock's digits, text), so the pet is the shape
 * that turns up at a NEW place: a group of lit dots whose shape (or its mirror image) was seen a moment ago a few dots
 * away, and which has left that place (digits that repeat stay where they are). Frames come in from the emulator task
 * every quarter second or so; a cut is the pet's dots (shades 0..3) in its box. Plain C, no ESP-IDF: also built on the
 * Mac to test it with the real ROMs (tools/classic/gpl/pettest.c). */
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include "cls_pet.h"

#define MAXW 48
#define MAXH 32
#define MAXC 8                                     /* groups of dots looked at per frame (more: a menu or text) */
#define HIST 12                                    /* earlier frames remembered (menus empty it) */
typedef struct { uint32_t h, hm; int8_t x, y, w, hh; } Comp;
typedef struct { int64_t t; int n; Comp c[MAXC]; } Frame;
static Frame s_hist[HIST];
static int s_hn, s_hi;
#define NSH 16                                     /* shapes remembered: the places each was seen */
typedef struct { uint32_t key; int64_t t; uint16_t pos[8]; uint8_t np, bad; } Shape;   /* pos: x | y << 8 */
static Shape s_sh[NSH];

void clp_reset(void) { s_hn = 0; s_hi = 0; memset(s_sh, 0, sizeof s_sh); }

static uint32_t shape_hash(const uint8_t *lab, const uint8_t *v, int W, int id, int x0, int y0, int w, int h, int mirror)
{
    uint32_t hs = 2166136261u;
    hs = (hs ^ (uint32_t)w) * 16777619u; hs = (hs ^ (uint32_t)h) * 16777619u;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            const int sx = x0 + (mirror ? w - 1 - x : x), i = (y0 + y) * W + sx;
            hs = (hs ^ (lab[i] == id ? v[i] : 0u)) * 16777619u;
        }
    return hs;
}

bool clp_feed(const uint8_t *dots, int W, int H, int64_t t_us, ClpCut *cut)
{
    if (W < 8 || H < 8 || W > MAXW || H > MAXH) return false;
    static uint8_t lab[MAXW * MAXH];
    static int16_t stk[MAXW * MAXH];
    memset(lab, 0, sizeof lab);
    Frame f = { t_us, 0, { { 0 } } };
    int bx0[MAXC + 1], by0[MAXC + 1], bx1[MAXC + 1], by1[MAXC + 1], cnt[MAXC + 1];
    int ncomp = 0, lit = 0;
    bool busy = false;
    for (int i = 0; i < W * H; i++) if (dots[i]) lit++;
    if (lit < 6 || lit * 3 > W * H) busy = true;   /* (nearly empty, or mostly lit: lights off, a full-screen picture) */
    for (int s = 0; s < W * H && !busy; s++) {
        if (!dots[s] || lab[s]) continue;
        if (ncomp == MAXC) { busy = true; break; } /* too many groups: a menu, text */
        const int id = ++ncomp;
        int sp = 0; stk[sp++] = (int16_t)s; lab[s] = (uint8_t)id;
        bx0[id] = W; by0[id] = H; bx1[id] = -1; by1[id] = -1; cnt[id] = 0;
        while (sp) {                               /* 8-connected: touching dots, also corner to corner */
            const int p = stk[--sp], px = p % W, py = p / W;
            cnt[id]++;
            if (px < bx0[id]) bx0[id] = px;
            if (px > bx1[id]) bx1[id] = px;
            if (py < by0[id]) by0[id] = py;
            if (py > by1[id]) by1[id] = py;
            for (int dy = -1; dy <= 1; dy++)
                for (int dx = -1; dx <= 1; dx++) {
                    const int nx = px + dx, ny = py + dy;
                    if (nx < 0 || ny < 0 || nx >= W || ny >= H) continue;
                    const int q = ny * W + nx;
                    if (dots[q] && !lab[q]) { lab[q] = (uint8_t)id; stk[sp++] = (int16_t)q; }
                }
        }
    }
    if (busy) { s_hn = 0; return false; }          /* (a menu: what was before says nothing about what comes next) */
    for (int id = 1; id <= ncomp; id++) {
        const int w = bx1[id] - bx0[id] + 1, h = by1[id] - by0[id] + 1;
        Comp *c = &f.c[f.n++];
        c->x = (int8_t)bx0[id]; c->y = (int8_t)by0[id]; c->w = (int8_t)w; c->hh = (int8_t)h;
        c->h = shape_hash(lab, dots, W, id, bx0[id], by0[id], w, h, 0);
        c->hm = shape_hash(lab, dots, W, id, bx0[id], by0[id], w, h, 1);
        if (cnt[id] < 6) c->h = c->hm = 0;         /* (specks: never the pet) */
    }
    /* the pet: a shape (or its mirror image) seen at 3+ different places (left/right or up/down: Umino's pet floats) within 20 s, never twice in one frame (digits
     * repeat), not at the left/right edge, not tiny, not most of the screen. A poop shifts once when another drops,
     * and wiggles back and forth on one spot; the pet walks about. */
    int best = -1;
    for (int k = 0; k < f.n; k++) {
        const Comp *c = &f.c[k];
        if (!c->h) continue;
        const uint32_t key = c->h < c->hm ? c->h : c->hm;
        int twice = 0;
        for (int m = 0; m < f.n; m++) if (f.c[m].h && (f.c[m].h < f.c[m].hm ? f.c[m].h : f.c[m].hm) == key) twice++;
        Shape *sh = NULL, *old = &s_sh[0];
        for (int i = 0; i < NSH; i++) {
            if (s_sh[i].key == key && t_us - s_sh[i].t < 20000000) { sh = &s_sh[i]; break; }
            if (s_sh[i].t < old->t) old = &s_sh[i];
        }
        if (!sh) { sh = old; memset(sh, 0, sizeof *sh); sh->key = key; }
        sh->t = t_us;
        if (twice > 1) sh->bad = 1;
        const uint16_t at = (uint16_t)((uint8_t)c->x | (uint8_t)c->y << 8);
        bool known = false;
        for (int i = 0; i < sh->np; i++) if (sh->pos[i] == at) known = true;
        if (!known && sh->np < 8) sh->pos[sh->np++] = at;
        if (sh->bad || c->w < 4 || c->hh < 4 || c->w * 4 > W * 3 || c->x == 0 || c->x + c->w >= W) continue;
        if (sh->np >= 3 && best < 0) best = k;
    }
    s_hist[s_hi] = f; s_hi = (s_hi + 1) % HIST; if (s_hn < HIST) s_hn++;
    if (best < 0 || !cut) return best >= 0;
    const Comp *c = &f.c[best];
    if (c->w > CLP_MAX || c->hh > CLP_MAX) return false;
    const int lid = best + 1;                      /* (groups were labelled 1, 2, .. in the order of f.c[]) */
    bool in[MAXC + 1] = { 0 };                     /* groups inside the pet's box are part of it: eyes, mouth (2026-12-16, */
    for (int id = 1; id <= ncomp; id++)            /* the owner's Digimon came out without its eyes) */
        in[id] = id == lid || (bx0[id] >= c->x && bx1[id] < c->x + c->w && by0[id] >= c->y && by1[id] < c->y + c->hh);
    /* a thin group just above the pet, within its width, also belongs to it: Angel's halo floats one row over its head
     * (2026-12-27, owner: the halo was missing) */
    int top = c->y;
    for (int id = 1; id <= ncomp; id++)
        if (!in[id] && bx0[id] >= c->x && bx1[id] < c->x + c->w && by1[id] < c->y && by1[id] >= c->y - 3 &&
            by1[id] - by0[id] < 3 && cnt[id] <= c->w + 4 && c->y + c->hh - by0[id] <= CLP_MAX) {
            in[id] = true;
            if (by0[id] < top) top = by0[id];
        }
    const int ch = c->y + c->hh - top;
    cut->w = (uint8_t)c->w; cut->h = (uint8_t)ch; cut->x = (uint8_t)c->x; cut->y = (uint8_t)top;
    for (int y = 0; y < ch; y++)
        for (int x = 0; x < c->w; x++) {
            const int i = (top + y) * W + c->x + x;
            cut->v[y * c->w + x] = in[lab[i]] ? dots[i] : 0;
        }
    return true;
}
