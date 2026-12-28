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
// At 4x the 512-wide virtual picture extends 16 samples past each edge
// of the 480-wide canvas. Clip in guest space before any DMA arithmetic.
// Bounds stay 4x2 aligned, including updates entirely off the panel.
enum { DV_INSET=4, DV_VIEW=DV_SIDE-2*DV_INSET };
static inline unsigned dv_crop(DcRegion *out,const DcRegion *in,unsigned count) {
    unsigned used=0;
    for(unsigned i=0;i<count;i++) {
        DcRegion a=in[i];
        if(a.l<DV_INSET)a.l=DV_INSET;
        if(a.t<DV_INSET)a.t=DV_INSET;
        if(a.r>DV_SIDE-DV_INSET)a.r=DV_SIDE-DV_INSET;
        if(a.b>DV_SIDE-DV_INSET)a.b=DV_SIDE-DV_INSET;
        if(a.l<a.r && a.t<a.b)out[used++]=a;
    }
    return used;
}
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

// D-Ark cards have narrow rows at the top, a wide centre and a second
// narrow band at the bottom. The first eight greedy joins used to force
// the remaining rows into a single (often nearly full-screen) window.
// Find the cheapest partition of at most 64 *ordered* row pairs. Bound
// scratch space to 194 bytes. Fall back to the bounded greedy plan if
// the unconstrained optimum would take more than eight DMA windows.
static inline unsigned dv_group_ark(const DvBands *bands,unsigned used,DcRegion *out) {
    if(used<2)return dv_group(bands,used,out);
    const DcRegion *r=bands->rows;
    // A rectangular change cannot benefit from any split.
    unsigned first=1;
    while(first<used && r[first].t==r[first-1].b && r[first].l==r[0].l &&
          r[first].r==r[0].r)++first;
    if(first==used){out[0]=dc_union(r[0],r[used-1]);return 1;}
    uint16_t cost[DV_SIDE/2+1];
    uint8_t next[DV_SIDE/2];
    cost[used]=0;
    for(int i=(int)used-1;i>=0;--i) {
        DcRegion box=r[i];
        unsigned best=UINT16_MAX,end=i+1;
        for(unsigned j=i;j<used;j++) {
            box=dc_union(box,r[j]);
            unsigned area=dc_area(box)+DC_WINDOW_COST;
            if(area>=best)break;
            unsigned value=area+cost[j+1];
            if(value<=best){best=value;end=j+1;}
        }
        cost[i]=(uint16_t)best;next[i]=(uint8_t)end;
    }
    unsigned count=0;
    for(unsigned i=0;i<used;) {
        if(count==DV_WINDOWS)return dv_group(bands,used,out);
        DcRegion box=r[i];
        unsigned end=next[i];
        while(++i<end)box=dc_union(box,r[i]);
        out[count++]=box;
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
