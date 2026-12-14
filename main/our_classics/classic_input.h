#ifndef TN_CLASSIC_INPUT_H
#define TN_CLASSIC_INPUT_H
#include <stdint.h>
#include <stdbool.h>
typedef struct {uint8_t candidate,stable;int64_t changed;} cl_debounce;
static inline uint8_t cl_debounce_sample(cl_debounce *d,uint8_t raw,int64_t now){
    if(raw!=d->candidate){d->candidate=raw;d->changed=now;}
    else if(now-d->changed>=3000)d->stable=raw;
    return d->stable;
}
/* v1.2.0 uses OR_TOP=0, OR_BOTTOM=1, OR_LEFT=2, OR_RIGHT=3.
 * Touch controller reports raw physical points. Match official keyboard transform.
 * Physical key order uses the official key_orient() in the ESP adapter. */
static inline void cl_touch_orient(int orientation,int *x,int *y){
    int tx=*x,ty=*y;
    switch(orientation){
    case 1: *x=239-tx;*y=239-ty;break;
    case 2: *x=ty;*y=239-tx;break;
    case 3: *x=239-ty;*y=tx;break;
    default:break;
    }
}
static inline uint8_t cl_yas_touch(int x,int y){
    if(x<0||x>=240||y<0||y>=240)return 0;
    unsigned col=(unsigned)x/80;
    if(y>=4&&y<60){static const uint8_t m[3]={0x80,0x40,0x20};return m[col];}
    if(y>=180&&y<236){static const uint8_t m[3]={0x10,8,4};return m[col];}
    return 0;
}
static inline uint8_t cl_map_phys(uint8_t raw,bool yas){
    if(yas)return (uint8_t)(((raw&1)?2:0)|((raw&4)?1:0));
    if((raw&5)==5)return 0;
    return (uint8_t)(((raw&1)<<2)|(raw&2)|((raw&4)>>2));
}
#endif
