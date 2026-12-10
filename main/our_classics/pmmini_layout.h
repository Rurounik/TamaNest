#ifndef TN_PMMINI_LAYOUT_H
#define TN_PMMINI_LAYOUT_H
#include <stdint.h>
#include <stdbool.h>
enum { PMM_A=1, PMM_B=2, PMM_C=4, PMM_UP=8, PMM_DOWN=16, PMM_LEFT=32, PMM_RIGHT=64, PMM_POWER=128 };
static inline uint8_t pmm_touch(int x,int y) {
    if(x<0||x>=240||y<0||y>=240)return 0;
    int d=x;uint8_t key=PMM_LEFT;
    if(239-x<d){d=239-x;key=PMM_RIGHT;}
    if(y<d){d=y;key=PMM_UP;}
    if(239-y<d){d=239-y;key=PMM_DOWN;}
    return d<80?key:0;
}
static inline uint8_t pmm_physical(uint8_t k){return (uint8_t)(((k&1u)?PMM_B:0)|((k&2u)?PMM_A:0));}
/* bit 0: 2x instead of 2.5x; bit 1: LCD matrix. Default 0 = old look. */
typedef struct { bool small,grid; } pmm_view;
static inline pmm_view pmm_view_decode(unsigned v){return (pmm_view){(v&1u)!=0,(v&2u)!=0};}
static inline unsigned pmm_view_encode(pmm_view v){return (v.small?1u:0u)|(v.grid?2u:0u);}
static inline int pmm_scale(pmm_view v){return v.small?4:5;}
static inline int pmm_x0(pmm_view v){return (480-96*pmm_scale(v))/2;}
static inline int pmm_y0(pmm_view v){return (480-64*pmm_scale(v))/2;}
static inline int pmm_pixel_index_view(int x,int y,pmm_view v){
    int s=pmm_scale(v);x-=pmm_x0(v);y-=pmm_y0(v);
    return x>=0&&x<96*s&&y>=0&&y<64*s?(y/s)*96+x/s:-1;
}
static inline int pmm_pixel_index(int x,int y){return pmm_pixel_index_view(x,y,(pmm_view){0});}
static inline uint16_t pmm_gray(uint8_t dark){unsigned v=255u-dark;return (uint16_t)(((v>>3)<<11)|((v>>2)<<5)|(v>>3));}
/* A low-contrast LCD separation: lighten dark pixels, gently shade light ones.
 * No hard black borders, no averaging across guest pixels. */
static inline uint8_t pmm_grid_dark(uint8_t dark){return (uint8_t)((3u*dark+112u+2u)/4u);}
/* Virtual 480px -> physical 240px adapter. Grid cells start/end on even
 * virtual coordinates: exact 2px cells or alternating 3/2px cells. */
static inline int pmm_cell_start(int cell,int s){return ((cell*s+1)/2)*2;}
static inline void pmm_render_row(uint16_t *dst,const uint8_t *frame,int y,pmm_view v,const uint16_t *pal,const uint16_t *edge,uint16_t black){
    int s=pmm_scale(v),x0=pmm_x0(v),ry=y-pmm_y0(v);
    if(ry<0||ry>=64*s){for(int x=0;x<480;x++)dst[x]=black;return;}
    for(int x=0;x<x0;x++)*dst++=black;
    if(!v.grid){
        const uint8_t *src=frame+(ry/s)*96;
        for(int x=0;x<96;x++){uint16_t c=pal[src[x]];for(int q=0;q<s;q++)*dst++=c;}
    }else{
        int row=(ry&~1)/s;
        bool bottom=(ry&~1)==pmm_cell_start(row+1,s)-2;
        const uint8_t *src=frame+row*96;
        for(int x=0;x<96;x++){
            int w=pmm_cell_start(x+1,s)-pmm_cell_start(x,s);
            uint16_t c=pal[src[x]],e=edge[src[x]];
            for(int q=0;q<w;q++)*dst++=(bottom||q>=w-2)?e:c;
        }
    }
    for(int x=x0+96*s;x<480;x++)*dst++=black;
}
#endif
