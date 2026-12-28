// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "digivice.h"

#ifdef __cplusplus
extern "C" {
#endif

// Optional PSRAM snapshot. Everything the display task needs is owned by
// the snapshot, including occlusion by stationary foreground objects.
enum { DV_PARTS=32, DV_TEXELS=32768, DV_CLEAR=0x20 };
typedef struct {
    int16_t x,y;
    int8_t dx,dy;
    uint8_t w,h,order;
    uint16_t start;
} DvPart;
typedef struct {
    // 64x64 scrolling layers share tiles across the left/right wrap.
    // Smaller sprites can occupy the same space, invalidating those keys.
    struct { uint32_t address,version; uint16_t attr; } tiles[DV_TEXELS/4096];
    unsigned count;
    bool selector; // project a centred 96 px menu after compositing
    DvPart parts[DV_PARTS];
    uint32_t rows[DV_SIDE/2];
    uint16_t base[DV_SIDE*DV_SIDE],end[DV_SIDE*DV_SIDE],texels[DV_TEXELS];
    // At least eight texels per row. Empty transparent rows are cheap
    // to skip even in a full-screen parallax layer.
    struct { uint8_t left,right,flat; } spans[DV_TEXELS/8];
    uint8_t depth[DV_SIDE*DV_SIDE];
} DvTween;

// Zero out->tiles before the first use with each cartridge.
// Consumed synchronously. Same guest state and native picture as dv_run.
// When the result is DV_FRAME, out->count is zero for a cut or still.
int dv_run_video(Digivice *d,unsigned elapsed_us,unsigned keys,unsigned budget,DvTween *out);

// One live worker turn, including any due timer and audio interrupts.
// May return DV_MORE early at a verified operation boundary.
// Always run one turn, even when elapsed time rounds to zero. Keep the
// unconsumed microseconds in the worker until the next call.
// Remaining guest wait in microseconds, or zero outside a known wait.
unsigned dv_wait_us(const Digivice *d);
unsigned dv_work_us(const Digivice *d,unsigned due);
int dv_work(Digivice *d,unsigned elapsed_us,unsigned keys,DvTween *out);

// Optional single-frame handoff for the Digivice worker. With a non-null
// join, DV_STAGED means the guest completed a frame and its immutable
// render inputs must be handed to exactly one consumer before the next
// core call. The worker can then continue executing the guest. join()
// must finish unclaimed work or wait for an active consumer. It never
// waits for panel I/O. Call dv_join_video before parking or stopping.
enum { DV_STAGED=DV_ERROR+1 };
typedef void (*DvJoinVideo)(void);
int dv_work_split(Digivice *d,unsigned elapsed_us,unsigned keys,DvTween *out,DvJoinVideo join);
void dv_compose_staged(Digivice *d);
void dv_join_video(Digivice *d);
#ifdef __cplusplus
}
#endif
