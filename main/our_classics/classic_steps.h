#ifndef TN_CLASSIC_STEPS_H
#define TN_CLASSIC_STEPS_H
#include <stdint.h>
#include <stdbool.h>
/* 8192 counts/g, 100 Hz host sampling. Orientation independent. A slowly
 * tracking baseline removes gravity; a short IIR suppresses high-frequency noise.
 * Each accepted footfall is delivered as a guest switch burst (3 rising edges). */
typedef struct {int64_t base,filtered,next,last;unsigned warm;bool armed;} cl_steps;
static inline bool cl_steps_sample(cl_steps *s,int64_t now,const int16_t a[3]){
    int64_t mag=(int64_t)a[0]*a[0]+(int64_t)a[1]*a[1]+(int64_t)a[2]*a[2];
    if(!s->warm||now-s->last>150000){s->base=mag;s->filtered=0;s->warm=1;s->armed=false;s->last=now;return false;}
    s->last=now;int64_t diff=mag-s->base;s->base+=diff/64;
    s->filtered+=(diff-s->filtered)/3;
    if(s->warm<16){s->warm++;return false;}
    if(s->filtered<=2000000)s->armed=true;
    if(s->armed&&s->filtered>=6500000&&now>=s->next){s->next=now+220000;s->armed=false;return true;}
    return false;
}
/* Guest cycle domain = 4 MHz host scheduler. 12 ms high and 12 ms low;
 * a real footfall corresponds to the three edges needed by the FFFD timer. */
typedef struct {uint64_t due;unsigned phases;bool high;} cl_step_burst;
static inline bool cl_step_burst_tick(cl_step_burst *b,uint64_t cyc,bool start,bool enabled){
    if(!enabled){b->high=false;b->phases=0;return false;}
    if(!b->phases&&start){b->phases=6;b->high=true;b->due=cyc+48000;return true;}
    if(b->phases&&cyc>=b->due){b->phases--;b->high=b->phases&&!b->high;b->due=cyc+48000;}
    return b->high;
}
#endif
