/* Physical LCD composition shared by all E0C6200 toys. No Colour pipeline changes. */
#ifndef TN_CLASSIC_RENDER_H
#define TN_CLASSIC_RENDER_H
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include "classic_palette.h"
#define CL_W 240
#define CL_H 240
#define CL_BG_BYTES (CL_W*CL_H*2)
#define CL_ICON_BYTES (8*24*3)
#define CL_ART_BYTES (CL_BG_BYTES+CL_ICON_BYTES)
#define CL_X 8
#define CL_Y 64
#define CL_PITCH 7
#define CL_ICON_SIZE 44
#define CL_ACTIVE_ICON_BYTES (8*CL_ICON_SIZE*CL_ICON_SIZE*sizeof(uint16_t))
#define CL_DOT_W (32*CL_PITCH)
#define CL_DOT_H (16*CL_PITCH)
#define CL_DOT_BYTES (CL_DOT_W*CL_DOT_H*sizeof(uint16_t))
#define CL_INK 0x18c3u
#define CL_PAPER 0xc638u
static inline uint32_t cl_crc32(const void *ptr,unsigned n){const uint8_t *p=ptr;uint32_t c=0xffffffffu;while(n--){c^=*p++;for(int k=0;k<8;k++)c=(c>>1)^(0xedb88320u&-(c&1u));}return ~c;}
static inline int cl_ix(unsigned k){return 8+60*(k&3);}
static inline int cl_iy(unsigned k){return k<4?16:180;}
static inline bool cl_mask(const uint8_t *icons,unsigned k,unsigned x,unsigned y){return (icons[k*72+y*3+x/8]>>(7-(x&7)))&1;}
/* Scale the original 24x24 silhouette to 32x32 with pixel-centred coverage.
 * No change to TCA1 assets or their CRCs. Blend only on cache rebuild or fallback. */
static inline unsigned cl_mask_at(const uint8_t *icons,unsigned k,int x,int y){
    return x>=0&&x<24&&y>=0&&y<24&&cl_mask(icons,k,(unsigned)x,(unsigned)y)?1u:0u;
}
static inline unsigned cl_icon_alpha(const uint8_t *icons,unsigned k,int x,int y){
    /* Pixel-centred resampling only for legacy 24px masks. HD2 uses native coverage. */
    int sx=((2*x+1)*24*128)/CL_ICON_SIZE-128,sy=((2*y+1)*24*128)/CL_ICON_SIZE-128;
    int ix=(sx+256)/256-1,iy=(sy+256)/256-1;
    unsigned fx=(unsigned)(sx-256*ix),fy=(unsigned)(sy-256*iy);
    unsigned a=cl_mask_at(icons,k,ix,iy)*(256-fx)*(256-fy)+cl_mask_at(icons,k,ix+1,iy)*fx*(256-fy)
        +cl_mask_at(icons,k,ix,iy+1)*(256-fx)*fy+cl_mask_at(icons,k,ix+1,iy+1)*fx*fy;
    return (a+512)/1024;
}
static inline uint16_t cl_mix64(uint16_t base,uint16_t ink,unsigned a){
    unsigned b=64-a;
    unsigned r=((base>>11)*b+(ink>>11)*a+32)>>6;
    unsigned g=(((base>>5)&63)*b+((ink>>5)&63)*a+32)>>6;
    unsigned v=((base&31)*b+(ink&31)*a+32)>>6;
    return (uint16_t)((r<<11)|(g<<5)|v);
}
/* Keep Yasashii's shell, lamp artwork and touch layout unchanged. A custom
 * palette tints only the matrix there. Other wallpaper artwork is retained
 * with a mild palette tint; wallpaper OFF uses the full palette paper. */
static inline uint16_t cl_paper_at(const uint16_t *bg,bool wallpaper,int x,int y){
    uint16_t base=wallpaper?bg[y*CL_W+x]:CL_PAPER;
    if(!cl_pal_selected)return base;
    if(cl_pal_yas&&(x<CL_X||x>=CL_X+CL_DOT_W||y<CL_Y||y>=CL_Y+CL_DOT_H))return base;
    return wallpaper?cl_mix64(base,cl_pal_pick(0,CL_PAPER),24):cl_pal_pick(0,CL_PAPER);
}
static inline uint16_t cl_ink(void){return cl_pal_pick(3,CL_INK);}
static inline uint16_t cl_ghost(uint16_t v){unsigned r=(v>>11)*15/16,g=((v>>5)&63)*15/16,b=(v&31)*15/16;return (r<<11)|(g<<5)|b;}
/* A crisp LCD cell, not a sprite blur: one full paper gap, a lightly
 * bevelled perimeter and a completely opaque centre. Each dot is independent. */
static inline unsigned cl_dot_alpha(int pitch,int x,int y){
    if(x==pitch-1||y==pitch-1)return 0;
    bool ex=x==0||x==pitch-2,ey=y==0||y==pitch-2;
    if(ex&&ey)return 40;
    if(x==0||y==0)return 54;
    if(ex||ey)return 59;
    return 64;
}
static inline uint16_t cl_dot_color(uint16_t paper,uint16_t ink,int pitch,int x,int y){
    unsigned a=cl_dot_alpha(pitch,x,y);
    return a==64?ink:a?cl_mix64(paper,ink,a):paper;
}
static inline uint16_t cl_pixel(const uint16_t *bg,const uint8_t *icons,const uint32_t rows[16],unsigned bits,bool wallpaper,int x,int y){
    uint16_t base=cl_paper_at(bg,wallpaper,x,y);
    if(x>=CL_X && x<CL_X+32*CL_PITCH && y>=CL_Y && y<CL_Y+16*CL_PITCH){unsigned dx=x-CL_X,dy=y-CL_Y;return cl_dot_color(base,((rows[dy/CL_PITCH]>>(dx/CL_PITCH))&1)?cl_ink():cl_ghost(base),CL_PITCH,dx%CL_PITCH,dy%CL_PITCH);}
    if((y>=16&&y<60)||(y>=180&&y<224)){
        unsigned k=(unsigned)x/60+(y>=180?4:0);
        int xx=x-cl_ix(k),yy=y-cl_iy(k);
        if(xx>=0&&xx<CL_ICON_SIZE&&yy>=0&&yy<CL_ICON_SIZE)
            return cl_mix64(base,((bits>>k)&1)?cl_ink():cl_ghost(base),cl_icon_alpha(icons,k,xx,yy));
    }
    return base;
}
/* Cache exact inactive LCD pixels in wire endian. Rebuild only at game entry
 * and on wallpaper toggle. Overlay active dots/icons in each output scanline. */
static inline uint16_t cl_wire(uint16_t c){return (uint16_t)((c>>8)|(c<<8));}
static inline void cl_cache_bg(uint16_t *cache,const uint16_t *bg,const uint8_t *mask,bool wallpaper){
    const uint32_t empty[16]={0};
    for(int y=0;y<CL_H;y++)for(int x=0;x<CL_W;x++)cache[y*CL_W+x]=cl_wire(cl_pixel(bg,mask,empty,0,wallpaper,x,y));
}
/* Active glyphs are cached as native RGB565 tiles (same dirty-region approach
 * as Yasashii). 16 KiB for all eight; optional exact fallback on allocation failure. */
static inline void cl_cache_icons(uint16_t *tiles,const uint16_t *bg,const uint8_t *mask,bool wallpaper){
    const uint32_t empty[16]={0};
    for(unsigned k=0;k<8;k++)for(int y=0;y<CL_ICON_SIZE;y++)for(int x=0;x<CL_ICON_SIZE;x++)
        tiles[(k*CL_ICON_SIZE+y)*CL_ICON_SIZE+x]=cl_wire(cl_pixel(bg,mask,empty,1u<<k,wallpaper,cl_ix(k)+x,cl_iy(k)+y));
}
/* Active dot region is cached once per wallpaper, so the hot path is
 * copying wire-endian words rather than repeatedly mixing RGB channels. */
static inline void cl_cache_dots(uint16_t *dots,const uint16_t *bg,bool wallpaper){
    for(int y=0;y<CL_DOT_H;y++)for(int x=0;x<CL_DOT_W;x++){
        uint16_t paper=cl_paper_at(bg,wallpaper,x+CL_X,y+CL_Y);
        dots[y*CL_DOT_W+x]=cl_wire(cl_dot_color(paper,cl_ink(),CL_PITCH,x%CL_PITCH,y%CL_PITCH));
    }
}
static inline void cl_cached_line_retro(uint16_t *out,const uint16_t *cache,const uint16_t *tiles,const uint16_t *dots,const uint16_t *bg,bool wallpaper,const uint8_t *mask,const uint32_t rows[16],unsigned bits,int x0,int x1,int y){
    const uint16_t *src=cache+y*CL_W+x0;
    for(int x=x0;x<x1;x++){uint16_t c=*src++;out[2*(x-x0)]=c;out[2*(x-x0)+1]=c;}
    if(y>=CL_Y&&y<CL_Y+CL_DOT_H&&(y-CL_Y)%CL_PITCH<CL_PITCH-1){
        int dy=y-CL_Y;
        uint32_t active=rows[dy/CL_PITCH];
        const uint16_t *dotline=dots?dots+dy*CL_DOT_W:NULL;
        while(active){
            unsigned k=(unsigned)__builtin_ctz(active);active&=active-1;
            int l=CL_X+(int)k*CL_PITCH,r=l+CL_PITCH-1;
            int left=l>x0?l:x0,right=r<x1?r:x1;
            for(int x=left;x<right;x++){
                uint16_t pixel=dotline?dotline[x-CL_X]:cl_wire(cl_dot_color(cl_paper_at(bg,wallpaper,x,y),cl_ink(),CL_PITCH,x-l,dy%CL_PITCH));
                out[2*(x-x0)]=pixel;out[2*(x-x0)+1]=pixel;
            }
        }
    }
    if((y>=16&&y<60)||(y>=180&&y<224)){
        unsigned first=y>=180?4:0;
        for(unsigned k=first;k<first+4;k++)if(bits&(1u<<k)){
            int l=cl_ix(k),yy=y-cl_iy(k);
            int left=l>x0?l:x0,right=l+CL_ICON_SIZE<x1?l+CL_ICON_SIZE:x1;
            const uint16_t *tile=tiles?tiles+(k*CL_ICON_SIZE+yy)*CL_ICON_SIZE:NULL;
            for(int x=left;x<right;x++){
                uint16_t pixel;
                if(tile)pixel=tile[x-l];
                else{
                    uint16_t base=cl_paper_at(bg,wallpaper,x,y);
                    pixel=cl_wire(cl_mix64(base,cl_ink(),cl_icon_alpha(mask,k,x-l,yy)));
                }
                out[2*(x-x0)]=pixel;out[2*(x-x0)+1]=pixel;
            }
        }
    }
}
/* Compatibility wrapper for the standalone raster regression tests. */
static inline void cl_cached_line_ex(uint16_t *out,const uint16_t *cache,const uint16_t *tiles,const uint16_t *bg,bool wallpaper,const uint8_t *mask,const uint32_t rows[16],unsigned bits,int x0,int x1,int y){
    cl_cached_line_retro(out,cache,tiles,NULL,bg,wallpaper,mask,rows,bits,x0,x1,y);
}
typedef bool (*cl_rect_cb)(void *,int,int,int,int);
/* One span per changed logical row. Choose the least estimated transfer
 * cost across each consecutive run, accounting for the actual DMA strip
 * capacity (2x2 physical RGB565 pixels per logical pixel). The 512-pixel
 * per-transaction penalty is a heuristic, not a hardware benchmark. */
#ifdef STRIP_BYTES
#define CL_STRIP_CAP STRIP_BYTES
#else
#define CL_STRIP_CAP 12288u /* standalone host test default */
#endif
static inline unsigned cl_rect_strips(int w,int h){
    unsigned rows=CL_STRIP_CAP/(8u*(unsigned)w);
    return rows?((unsigned)h+rows-1u)/rows:UINT32_MAX/512u;
}
static inline unsigned cl_rect_cost(int w,int h){return (unsigned)(w*h)+512u*cl_rect_strips(w,h);}
static inline bool cl_spans(const int *left,const int *right,int h,int x0,int y0,int pitch,cl_rect_cb emit,void *arg){
    /* All supported matrices have at most 31 logical rows. No allocation. */
    if(h<0||h>32)return false;
    unsigned best[33];int end_at[32];best[h]=0;
    for(int y=h-1;y>=0;y--){
        if(left[y]>=right[y]){best[y]=best[y+1];end_at[y]=y+1;continue;}
        int l=left[y],r=right[y];best[y]=UINT32_MAX;end_at[y]=y+1;
        for(int e=y;e<h&&left[e]<right[e];e++){
            if(left[e]<l)l=left[e];
            if(right[e]>r)r=right[e];
            unsigned cost=cl_rect_cost((r-l)*pitch,(e-y+1)*pitch)+best[e+1];
            if(cost<=best[y]){best[y]=cost;end_at[y]=e+1;}
        }
    }
    for(int y=0;y<h;){
        if(left[y]>=right[y]){y++;continue;}
        int end=end_at[y],l=left[y],r=right[y];
        for(int e=y+1;e<end;e++){
            if(left[e]<l)l=left[e];
            if(right[e]>r)r=right[e];
        }
        if(!emit(arg,x0+l*pitch,y0+y*pitch,x0+r*pitch,y0+end*pitch))return false;
        y=end;
    }
    return true;
}
static inline bool cl_dirty(const uint32_t old[16],const uint32_t now[16],unsigned oldicons,unsigned icons,bool full,cl_rect_cb emit,void *arg){
    if(full)return emit(arg,0,0,CL_W,CL_H);
    int left[16],right[16];
    for(int y=0;y<16;y++){
        uint32_t d=old[y]^now[y];left[y]=d?(int)__builtin_ctz(d):0;right[y]=d?32-(int)__builtin_clz(d):0;
    }
    if(!cl_spans(left,right,16,CL_X,CL_Y,CL_PITCH,emit,arg))return false;
    unsigned diff=oldicons^icons;for(unsigned k=0;k<8;k++)if(diff&(1u<<k))if(!emit(arg,cl_ix(k),cl_iy(k),cl_ix(k)+CL_ICON_SIZE,cl_iy(k)+CL_ICON_SIZE))return false;
    return true;
}
/* UI-owned coherent LCD latch: wait for a repeated image or bound the delay
 * of continuous motion. Nothing changes in the emulator or its saved state. */
typedef struct {uint32_t candidate[16],shown[16];uint8_t candidate_icons,shown_icons;bool initialized,pending;int64_t since,changed;} cl_video_latch;
static inline void cl_video_sample(cl_video_latch *v,const uint32_t rows[16],uint8_t icons,int64_t now,bool force){
    if(force||!v->initialized){memcpy(v->candidate,rows,sizeof v->candidate);memcpy(v->shown,rows,sizeof v->shown);v->candidate_icons=v->shown_icons=icons;v->initialized=true;v->pending=false;return;}
    bool changed=icons!=v->candidate_icons||memcmp(v->candidate,rows,sizeof v->candidate)!=0;
    if(changed){memcpy(v->candidate,rows,sizeof v->candidate);v->candidate_icons=icons;v->changed=now;if(!v->pending){v->since=now;v->pending=true;}}
    if(v->pending&&((!changed&&now-v->changed>=3000)||now-v->since>=18000)){
        memcpy(v->shown,v->candidate,sizeof v->shown);v->shown_icons=v->candidate_icons;v->pending=false;
    }
}
/* Absolute presentation deadline, never burst-render missed frames. UI-only;
 * never used for CPU, RTC, audio or save scheduling. */
static inline unsigned cl_advance_frame(int64_t *next,int64_t finished,unsigned period){
    if(!*next){*next=finished+(int64_t)period;return 0;}
    uint64_t late=finished>*next?(uint64_t)(finished-*next):0;
    uint64_t missed=late/period;
    *next+=(int64_t)((missed+1u)*period);
    return missed>UINT32_MAX?UINT32_MAX:(unsigned)missed;
}
#endif
