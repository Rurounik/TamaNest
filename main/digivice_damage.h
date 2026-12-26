// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <string.h>
#include "digivice.h"
#include "dmc_damage.h"

// Update the mailbox against the last *displayed* image. A skipped frame
// must not leave a stale sprite on the panel. Group 4x2 cells for both
// panels (including 1/2 and 3/2 scaling) and limit the DMA window count.
enum { DV_WINDOWS=8 };
_Static_assert(DV_SIDE==128 && (int)DV_WINDOWS<=DC_MAX_WINDOWS,"Digivice display geometry");
// The worker updates the private mailbox and publishes at most one span
// per row pair. The UI alone merges the spans and owns the DMA windows.
typedef struct {DcRegion rows[DV_SIDE/2];} DvBands;
static unsigned dv_capture(uint16_t *shown,const uint16_t *image,DvBands *bands,
                           const DvBounds *bounds) {
    unsigned count=0;
    for(int y=0;y<DV_SIDE;y+=2) {
        uint16_t *a=shown+y*DV_SIDE;
        const uint16_t *b=image+y*DV_SIDE;
        // Do not stream both 32 KiB PSRAM buffers through the cache
        // when only a small sprite moved. Keep the wide comparison for
        // scene changes and for catching up after missed frames.
        if(bounds && bounds->left[y]>=bounds->right[y] &&
           bounds->left[y+1]>=bounds->right[y+1])continue;
        if((!bounds || (!bounds->left[y] && bounds->right[y]==DV_SIDE &&
                        !bounds->left[y+1] && bounds->right[y+1]==DV_SIDE))
           && !memcmp(a,b,4*DV_SIDE))continue;
        int l=DV_SIDE,r=0;
        for(int row=0;row<2;row++,a+=DV_SIDE,b+=DV_SIDE) {
            int x=bounds?bounds->left[y+row]:0;
            int end=bounds?bounds->right[y+row]:DV_SIDE;
            while(x<end && a[x]==b[x])++x;
            if(x>=end)continue;
            while(a[end-1]==b[end-1])--end;
            memcpy(a+x,b+x,(end-x)*sizeof(*a));
            if(x<l)l=x;
            if(end>r)r=end;
        }
        if(l>=r)continue;
        bands->rows[count++]=(DcRegion){l&~3,y,(r+3)&~3,y+2};
    }
    return count;
}
static unsigned dv_group(const DvBands *bands,unsigned used,DcRegion *regions) {
    unsigned count=0;
    for(unsigned i=0;i<used;i++) {
        DcRegion cur=bands->rows[i];
        if(count) {
            DcRegion *prev=&regions[count-1],wide=dc_union(*prev,cur);
            if(count==DV_WINDOWS || dc_area(wide)<=dc_area(*prev)+dc_area(cur)+DC_WINDOW_COST) {
                *prev=wide;continue;
            }
        }
        regions[count++]=cur;
    }
    return count;
}

// Synchronous entry point for panel regression tests.
static inline unsigned dv_damage(uint16_t *shown,const uint16_t *image,DcRegion *regions,
                                 const DvBounds *bounds) {
    DvBands bands;
    unsigned n=dv_capture(shown,image,&bands,bounds);
    return dv_group(&bands,n,regions);
}
