#ifndef TN_CLASSIC_YAS_H
#define TN_CLASSIC_YAS_H
#include "classic_render.h"
static inline uint8_t cl_yas_lamps(uint8_t raw){return (uint8_t)((raw^0x3fu)&0x3fu);}
static inline int cl_yas_cx(unsigned k){return 40+80*(k%3);}
static inline int cl_yas_cy(unsigned k){return k<3?32:208;}
static inline void cl_yas_line(uint16_t *out,const uint16_t *cache,const uint16_t *dots,const uint16_t *bg,const uint32_t rows[16],unsigned lamps,int x0,int x1,int y,bool wallpaper){
    static const uint8_t zero[CL_ICON_BYTES]={0};
    cl_cached_line_retro(out,cache,NULL,dots,bg,wallpaper,zero,rows,0,x0,x1,y);
    if(!wallpaper||(y>=60&&y<180))return;
    unsigned first=y<60?0:3;
    for(unsigned k=first;k<first+3;k++)if(lamps&(1u<<k)){
        int dy=y-cl_yas_cy(k);if(dy<-25||dy>25)continue;
        int l=cl_yas_cx(k)-25,r=l+51;if(l<x0)l=x0;if(r>x1)r=x1;
        for(int x=l;x<r;x++){int dx=x-cl_yas_cx(k),d=dx*dx+dy*dy;if(d>=20*20&&d<=25*25){out[2*(x-x0)]=cl_wire(0xfac7);out[2*(x-x0)+1]=cl_wire(0xfac7);}}
    }
}
static inline bool cl_yas_dirty(const uint32_t old[16],const uint32_t now[16],unsigned oldlights,unsigned lights,bool full,cl_rect_cb emit,void *arg){
    if(!cl_dirty(old,now,0,0,full,emit,arg))return false;
    if(full)return true;
    for(unsigned k=0;k<6;k++)if((oldlights^lights)&(1u<<k)){
        int x=cl_yas_cx(k),y=cl_yas_cy(k);if(!emit(arg,x-25,y-25,x+26,y+26))return false;
    }
    return true;
}
/* With wallpaper off, keep only the circular artwork, never its rectangular
 * background. State 0 lives in the base art, the three other states in TCY2.
 * Wallpaper-on remains byte-identical to R2k. */
static inline void cl_yas_art_line(uint16_t *out,const uint16_t *tiles,const uint16_t *bg,unsigned lights,unsigned pressed,int x0,int x1,int y,bool wallpaper){
    if(y>=60&&y<180)return;
    unsigned first=y<60?0:3;int yy=y-(first?180:0);
    for(unsigned k=first;k<first+3;k++){
        unsigned state=((lights>>k)&1u)|(((pressed>>k)&1u)<<1);
        if(wallpaper&&(!state||!tiles))continue;
        int a=(int)(k%3)*80,l=a>x0?a:x0,r=a+80<x1?a+80:x1;
        const uint16_t *src=tiles&&state?tiles+((k*3u+state-1u)*60u+(unsigned)yy)*80u:bg+y*240+a;
        for(int x=l;x<r;x++){
            int dx=x-cl_yas_cx(k),dy=y-cl_yas_cy(k),d=dx*dx+dy*dy;
            if(!wallpaper&&d>27*27)continue;
            uint16_t c=src[x-a];
            if(!wallpaper&&!tiles&&state&&d>=20*20&&d<=25*25)c=(state&1u)?0xfac7u:0xed6au;
            if(!wallpaper&&d>25*25){
                /* Feather the outer 2 px into the plain paper, avoiding a ring
                 * of the old wallpaper. Exact original centre is retained. */
                unsigned alpha=d>=27*27?0u:(unsigned)((27*27-d)*64/(27*27-25*25));
                c=cl_mix64(cl_paper_at(bg,false,x,y),c,alpha);
            }
            c=cl_wire(c);out[2*(x-x0)]=c;out[2*(x-x0)+1]=c;
        }
    }
}
#endif
