#pragma once
#include <stdint.h>
#include <stdbool.h>

/* Whole-window handoff used by M!X/Colors and by the Wonder Garden adapter.
 * The caller owns the pixels. The gate only groups completed writes. */
typedef struct {
    uint64_t writes, quiet_ns, since_ns;
    bool entered, pending, meta_pending;
    uint8_t madctl, inv;
} r02_colour_gate_t;

static inline uint64_t colour_deadline_ns(uint32_t area, bool capped)
{
    if (area>=2048u) return capped ? 50000000ULL : 40000000ULL;
    return capped ? 25000000ULL : 16000000ULL;
}

static inline unsigned colour_settle_ms(uint32_t area)
{
    return area>=2048u ? 12u : 6u;
}

static inline bool colour_window_ready(r02_colour_gate_t *g, uint64_t ns,
        uint64_t writes, bool complete, unsigned area, bool capped,
        uint8_t madctl, uint8_t inv)
{
    const bool meta=!g->entered || g->madctl!=madctl || g->inv!=inv;
    if (!g->entered || ns<g->quiet_ns) {
        g->entered=true; g->pending=true; g->meta_pending=true; g->writes=writes;
        g->quiet_ns=g->since_ns=ns; g->madctl=madctl; g->inv=inv;
    } else if (g->writes!=writes || !complete || meta || area) {
        if (!g->pending) g->since_ns=ns;
        if (g->writes!=writes || !complete || meta) g->quiet_ns=ns;
        g->writes=writes; g->pending=true;
        if (meta) { g->meta_pending=true; g->madctl=madctl; g->inv=inv; }
    }
    if (!g->pending || !complete) return false;
    uint64_t settle=colour_settle_ms(area)*1000000ULL;
    return ns-g->quiet_ns>=settle || ns-g->since_ns>=colour_deadline_ns(area,capped);
}

/* M!X and Wonder both publish under the same ready-buffer lock.
 * Only the producer owns src. Never lend it to the display task. */
#include <string.h>
static inline bool colour_publish(void *dst,const void *src,size_t bytes)
{
    if (!memcmp(dst,src,bytes)) return false;
    memcpy(dst,src,bytes);
    return true;
}
