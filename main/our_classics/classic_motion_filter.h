#ifndef TN_CLASSIC_MOTION_FILTER_H
#define TN_CLASSIC_MOTION_FILTER_H
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
/* QMI8658 +/-4g, 8192 counts/g. Keep the original other-pet thresholds;
 * Tamaotch permits a modestly smaller impact, not a stationary tilt. */
typedef struct {int32_t prev[3];int64_t pulse_end,next_event;unsigned warm;bool have;} cl_motion_filter;
static inline void cl_mf_reset(cl_motion_filter *f){memset(f,0,sizeof *f);}
static inline bool cl_mf_sample_profile(cl_motion_filter *f,int64_t now,const int16_t a[3],bool allowed,bool tama){
    int64_t delta=0,mag=0;
    for(int k=0;k<3;k++){int32_t d=(int32_t)a[k]-f->prev[k];delta+=(int64_t)d*d;mag+=(int64_t)a[k]*a[k];f->prev[k]=a[k];}
    if(!allowed){f->pulse_end=0;f->warm=0;f->have=tama;return false;}
    if(!f->have){f->have=true;f->warm=0;return false;}
    if(f->warm<3){f->warm++;return false;}
    int64_t d=tama?2867:4096,hi=tama?10240:11059,lo=tama?6144:5325;
    if(now>=f->next_event && delta>=d*d && (mag>=hi*hi||mag<=lo*lo)){
        f->pulse_end=now+40000;f->next_event=now+140000;
    }
    return now<f->pulse_end;
}
static inline bool cl_mf_sample(cl_motion_filter *f,int64_t now,const int16_t a[3],bool allowed){return cl_mf_sample_profile(f,now,a,allowed,false);}
#endif
