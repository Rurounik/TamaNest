/* Vintage UI pet preview, derived from WavieGotchi's 1.10.0 cls_pet.c
 * (GPL-3.0), adapted to the fixed Vintage registry and coherent LCD dots.
 * No guest writes, no guessed sprites. A shape must move to three distinct
 * places, and repeated identical groups in one image are disqualified. */
#ifndef VINTAGE_PET_DETECT_H
#define VINTAGE_PET_DETECT_H
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#define VP_W 48
#define VP_H 32
#define VP_N (VP_W * VP_H)
#define VP_COMPONENTS 8
#define VP_SHAPES 16
typedef struct {uint32_t key;int64_t t;uint16_t pos[8];uint8_t n,bad;} vp_shape;
typedef struct {uint8_t x,y,w,h;uint32_t hash,mirror;} vp_comp;
typedef struct {uint8_t w,h;uint8_t dots[VP_N];} vp_cut;
typedef struct {vp_shape shapes[VP_SHAPES];uint8_t labels[VP_N];uint16_t queue[VP_N];} vp_detector;
static inline void vp_reset(vp_detector *d){memset(d,0,sizeof *d);}
static inline uint32_t vp_hash(const uint8_t *labels,const uint8_t *dots,int W,int id,int x0,int y0,int w,int h,bool mirror){
    uint32_t v=2166136261u;v=(v^(uint32_t)w)*16777619u;v=(v^(uint32_t)h)*16777619u;
    for(int y=0;y<h;y++)for(int x=0;x<w;x++){int p=(y0+y)*W+x0+(mirror?w-1-x:x);v=(v^(labels[p]==id?dots[p]:0u))*16777619u;}
    return v;
}
static inline bool vp_feed(vp_detector *d,const uint8_t *dots,int W,int H,int64_t now,vp_cut *out){
    if(W<8||H<8||W>VP_W||H>VP_H)return false;
    int lit=0;for(int i=0;i<W*H;i++)if(dots[i])lit++;
    if(lit<6||lit*3>W*H)return false;
    memset(d->labels,0,(size_t)W*H);vp_comp c[VP_COMPONENTS];int n=0;
    for(int s=0;s<W*H;s++){
        if(!dots[s]||d->labels[s])continue;
        if(n==VP_COMPONENTS)return false;
        int id=++n,sp=0,x0=W,y0=H,x1=-1,y1=-1,count=0;
        d->queue[sp++]=(uint16_t)s;d->labels[s]=(uint8_t)id;
        while(sp){int p=d->queue[--sp],x=p%W,y=p/W;count++;
            if(x<x0)x0=x;
            if(x>x1)x1=x;
            if(y<y0)y0=y;
            if(y>y1)y1=y;
            for(int dy=-1;dy<=1;dy++)for(int dx=-1;dx<=1;dx++){
                int nx=x+dx,ny=y+dy;if(nx<0||ny<0||nx>=W||ny>=H)continue;
                int q=ny*W+nx;if(!dots[q]||d->labels[q])continue;
                d->labels[q]=(uint8_t)id;d->queue[sp++]=(uint16_t)q;
            }
        }
        vp_comp *a=&c[n-1];a->x=(uint8_t)x0;a->y=(uint8_t)y0;a->w=(uint8_t)(x1-x0+1);a->h=(uint8_t)(y1-y0+1);
        a->hash=count>=6?vp_hash(d->labels,dots,W,id,x0,y0,a->w,a->h,false):0;
        a->mirror=count>=6?vp_hash(d->labels,dots,W,id,x0,y0,a->w,a->h,true):0;
    }
    int best=-1;
    for(int k=0;k<n;k++){
        vp_comp *a=&c[k];if(!a->hash)continue;
        uint32_t key=a->hash<a->mirror?a->hash:a->mirror;int twice=0;
        for(int j=0;j<n;j++)if(c[j].hash&&(c[j].hash<c[j].mirror?c[j].hash:c[j].mirror)==key)twice++;
        vp_shape *sh=NULL,*old=&d->shapes[0];
        for(int j=0;j<VP_SHAPES;j++){
            vp_shape *q=&d->shapes[j];if(q->key==key&&now-q->t<20000000LL){sh=q;break;}
            if(!q->key||q->t<old->t)old=q;
        }
        if(!sh){sh=old;memset(sh,0,sizeof *sh);sh->key=key;}
        sh->t=now;if(twice>1)sh->bad=1;
        uint16_t p=(uint16_t)(a->x|a->y<<8);bool found=false;
        for(int j=0;j<sh->n;j++)if(sh->pos[j]==p)found=true;
        if(!found&&sh->n<8)sh->pos[sh->n++]=p;
        if(sh->bad||sh->n<3||a->w<4||a->h<4||a->w*4>W*3||a->x==0||a->x+a->w>=W)continue;
        if(best<0)best=k;
    }
    if(best<0)return false;
    vp_comp *a=&c[best];bool in[VP_COMPONENTS+1]={0};
    for(int i=0;i<n;i++)in[i+1]=i==best||(c[i].x>=a->x&&c[i].y>=a->y&&c[i].x+c[i].w<=a->x+a->w&&c[i].y+c[i].h<=a->y+a->h);
    out->w=a->w;out->h=a->h;
    for(int y=0;y<a->h;y++)for(int x=0;x<a->w;x++){int p=(y+a->y)*W+x+a->x;out->dots[y*a->w+x]=in[d->labels[p]]?dots[p]:0;}
    return true;
}
#endif
