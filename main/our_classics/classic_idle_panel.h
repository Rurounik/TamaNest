#ifndef CLASSIC_IDLE_PANEL_H
#define CLASSIC_IDLE_PANEL_H
#include <stdint.h>
#include <stdbool.h>
#define CL_IDLE_PANEL_US INT64_C(30000000)
#define CL_IDLE_HOME_US INT64_C(15000000)
#define CL_IDLE_EVENT_GAP_US INT64_C(3000000)
/* Host display only. Independent physical idle deadline: background ROM
 * tones, synthetic keys and sensor noise cannot indefinitely reset it.
 * New isolated guest events can wake a dark display. Never change guest state. */
typedef struct {
    int64_t last_activity,last_sound,last_motion,last_now,home_since;
    uint32_t keys,sound,motion;bool initialized,home;
} cl_idle_panel;
static inline bool cl_idle_tick(cl_idle_panel *p,int64_t now,uint32_t keys,uint32_t sound,uint32_t motion,bool inhibit,bool off,bool home,bool native_wake){
    if(!p->initialized||now<p->last_now){
        *p=(cl_idle_panel){.last_activity=now,.last_sound=now,.last_motion=now,.last_now=now,.home_since=now,.keys=keys,.sound=sound,.motion=motion,.initialized=true,.home=home};
        return false;
    }
    bool key_event=keys!=p->keys;
    bool sound_event=sound!=p->sound, motion_event=motion!=p->motion;
    bool sound_wake=sound_event&&now-p->last_sound>=CL_IDLE_EVENT_GAP_US;
    bool motion_wake=motion_event&&now-p->last_motion>=CL_IDLE_EVENT_GAP_US;
    if(sound_event)p->last_sound=now;
    if(motion_event)p->last_motion=now;
    if(home!=p->home){p->home_since=now;p->home=home;}
    p->last_now=now;p->keys=keys;p->sound=sound;p->motion=motion;
    if(key_event||inhibit||native_wake||(off&&(sound_wake||motion_wake))){p->last_activity=now;return false;}
    int64_t timeout=home&&now-p->home_since>=CL_IDLE_HOME_US?CL_IDLE_HOME_US:CL_IDLE_PANEL_US;
    /* Do not wake an already-dark panel just because the home flag changed. */
    return off||now-p->last_activity>=timeout;
}
#endif
