// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>
#include "dmc.h"

/* Shared by the 96-row GPCE4 panel and 128-row PIX panel.
 * AMOLED windows have even boundaries. Merge each pair of scanlines and
 * keep their horizontal extents. Y is monotonic, so a split between two
 * entries never overlaps either panel window. */
typedef struct {uint8_t l,t,r,b;} DcRegion;
typedef struct {DcRegion row[128/2];unsigned n;} DcDamage;
static inline DcRegion dc_union(DcRegion a,DcRegion b){
    a.l=a.l<b.l?a.l:b.l;
    a.r=a.r>b.r?a.r:b.r;
    a.b=b.b;
    return a;
}
static inline int dc_area(DcRegion a){return (a.r-a.l)*(a.b-a.t);}
static inline void dc_damage_add(DcDamage *d,int y,int left,int right){
    DcRegion r={(uint8_t)(left&~1),(uint8_t)(y&~1),(uint8_t)((right+1)&~1),(uint8_t)((y+2)&~1)};
    if(d->n && d->row[d->n-1].t==r.t)d->row[d->n-1]=dc_union(d->row[d->n-1],r);
    else d->row[d->n++]=r;
}
/* Consider every gap once. Only open another window if it avoids at
 * least 2200 expanded pixels (~4.3 KiB). Bound the setup cost to four
 * regions per update. A solid rectangle always uses one region. */
static inline unsigned dc_split(const DcRegion *row,unsigned n,int z,DcRegion *whole,int *gain){
    DcRegion tail[128/2];
    tail[n-1]=row[n-1];
    for(unsigned i=n-1;i>0;i--)tail[i-1]=dc_union(row[i-1],tail[i]);
    *whole=tail[0];
    *gain=0;
    if(n<2 || dc_area(*whole)*z*z<2200)return 0;
    DcRegion a=row[0];
    int best=dc_area(*whole);
    unsigned cut=0;
    for(unsigned i=1;i<n;i++){
        int area=dc_area(a)+dc_area(tail[i]);
        if(area<best){best=area;cut=i;}
        a=dc_union(a,row[i]);
    }
    *gain=(dc_area(*whole)-best)*z*z;
    return *gain>=2200 ? cut : 0;
}
static inline DcRegion dc_cover(const DcRegion *p,unsigned n){
    DcRegion a=p[0];
    for(unsigned i=1;i<n;i++)a=dc_union(a,p[i]);
    return a;
}
static inline unsigned dc_windows(const DcDamage *d,int z,DcRegion *out){
    if(!d->n)return 0;
    unsigned edge[5]={0,d->n};
    unsigned count=1;
    while(count<4){
        int best=0;
        unsigned at=0,split=0;
        for(unsigned i=0;i<count;i++){
            int gain;
            unsigned k=dc_split(d->row+edge[i],edge[i+1]-edge[i],z,out+i,&gain);
            if(k && gain>best){best=gain;at=i;split=edge[i]+k;}
        }
        if(!split)return count;
        for(unsigned i=count;i>at;i--)edge[i+1]=edge[i];
        edge[at+1]=split;
        count++;
    }
    for(unsigned i=0;i<count;i++)
        out[i]=dc_cover(d->row+edge[i],edge[i+1]-edge[i]);
    return count;
}
