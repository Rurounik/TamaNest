#ifndef TN_SPLB_PRESENT_H
#define TN_SPLB_PRESENT_H
#include <stdint.h>
#include <stdbool.h>
/* Guest cycles at 4 MHz. Qualify new tones for 2 ms, silence immediately.
 * This is a host presentation guard, not a change to guest timer state. */
typedef struct {uint32_t candidate, output;uint64_t since;} tn_splb_audio;
static inline uint32_t tn_splb_audio_tick(tn_splb_audio *a,uint32_t hz,uint64_t now){
    if(!hz){a->candidate=a->output=0;a->since=now;return 0;}
    if(hz!=a->candidate){a->candidate=hz;a->since=now;}
    if(now-a->since>=8000u)a->output=hz;
    return a->output;
}
/* Publish only stable snapshots (2 ms) or a bounded 25 ms deadline.
 * Continuous guest animation must never starve the renderer. */
typedef struct {uint64_t changed_at,first;bool pending;} tn_splb_video;
static inline bool tn_splb_video_tick(tn_splb_video *v,bool changed,bool different,uint64_t now){
    if(changed)v->changed_at=now;
    if(!different){v->pending=false;return false;}
    if(!v->pending){v->pending=true;v->first=now;v->changed_at=now;}
    if(now-v->changed_at>=8000u||now-v->first>=100000u){v->pending=false;return true;}
    return false;
}
#endif
