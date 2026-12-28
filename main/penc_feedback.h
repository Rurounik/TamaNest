// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "dmc.h"

// One short pulse can span several GPCE4 steps. The firmware accepts
// IOA1 by reloading its 60 ms contact timer, also in the Godzilla egg
// screen where the visible training counter is not in use.
typedef struct {
    unsigned request;  // published by the worker, cleared by the DAC
    unsigned pos,level,old_pos,old_level;  // DAC task only
} PencFeedback;
enum { PENC_STOP=3, PENC_FADE=96, PENC_RATE=32000 };

static inline void penc_stop(PencFeedback *fx){
    __atomic_store_n(&fx->request,PENC_STOP,__ATOMIC_RELEASE);
}
static inline bool penc_step(PencFeedback *fx,Dmc *d,uint32_t us,uint8_t keys,
                             uint64_t ns,DmcToneSink emit){
    if(!(keys&DMC_SHAKE))return dmc_step_audio(d,us,keys,ns,emit);
    const DmcPendulumState before=dmc_pendulum_state(d);
    if(!dmc_step_audio(d,us,keys,ns,emit))return false;
    const DmcPendulumState after=dmc_pendulum_state(d);
    if(after.timer_ms>before.timer_ms && after.timer_ms<=60 && after.volume<=2){
        if(after.volume)__atomic_store_n(&fx->request,after.volume,__ATOMIC_RELEASE);
        else penc_stop(fx);
    }
    return true;
}

/* (TamaNest 2026-12-23) Rurounik's PIX13 plays a recorded rattle here (penc_karakara_01.inc). Its source is not
 * stated ("audio assets remain separate from the software licence"), so TamaNest leaves it out until that is known:
 * the shake is detected and reaches the game as before, only this extra rattle is silent. */
static const int16_t penc_karakara[1]={0};
enum { PENC_FRAMES=sizeof(penc_karakara)/sizeof(penc_karakara[0]) };

// Mix after the selected buzzer filter, even when the guest note queue
// temporarily needs silence. At fast cadences a 3 ms crossfade starts the
// next attack immediately instead of stacking sounds or building a backlog.
static inline bool penc_mix(PencFeedback *fx,int16_t *pcm,unsigned frames,int volume){
    if(PENC_FRAMES<=1){__atomic_store_n(&fx->request,0,__ATOMIC_RELEASE);fx->level=fx->old_level=0;return false;}   /* (TamaNest: no sample) */
    unsigned cmd=__atomic_load_n(&fx->request,__ATOMIC_ACQUIRE);
    if(cmd)cmd=__atomic_exchange_n(&fx->request,0,__ATOMIC_ACQ_REL);
    if(cmd==PENC_STOP || volume<=0){
        fx->old_level=fx->level=0;
        return false;
    }
    if(cmd){
        fx->old_pos=fx->pos;
        fx->old_level=fx->level;
        fx->pos=0;
        fx->level=cmd;
    }
    if(!fx->level)return false;
    if(volume>100)volume=100;
    // At SOUND 50% the PenC effect plays the original PIX9 PCM at unity.
    // Use the extra 12% only when the buzzer is silent for this block.
    int shake_volume=volume<=50 ? 2*volume : 100+(volume-50)/4;
    if(shake_volume>100){
        for(unsigned i=0;i<frames;++i){
            if(pcm[i]){shake_volume=100;break;}
        }
    }
    for(unsigned i=0;i<frames && fx->level;++i){
        int sound=penc_karakara[fx->pos]*(int)fx->level;
        if(fx->old_level){
            int old=penc_karakara[fx->old_pos]*(int)fx->old_level;
            int t=(int)fx->pos;
            sound=(old*(PENC_FADE-t)+sound*t)/PENC_FADE;
            if(++fx->old_pos==PENC_FRAMES || t+1==PENC_FADE)fx->old_level=0;
        }
        sound=sound*shake_volume/200;
        // Keep the native tone and use its remaining headroom for the rattle.
        int base=pcm[i],room=32768-(base<0?-base:base);
        pcm[i]=(int16_t)(base+(sound*room)/32768);
        if(++fx->pos==PENC_FRAMES)fx->level=0;
    }
    return true;
}
