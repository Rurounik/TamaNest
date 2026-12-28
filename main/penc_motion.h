// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

// PenC only. QMI8658 in +/-4 g mode. Work in 1/1024 g so all three
// components fit in a signed 32-bit dot product, even at full scale.
enum { PENC_MIN_STROKE_US=136000 };

typedef struct {
    int32_t gravity[3],prev[3],axis[3];
    int64_t last_sample,ready,stroke,last_motion,reverse;
    int32_t peak2,recoil2,return2;
    bool primed,allow_soft;
} PencMotion;

static inline int32_t penc_dot(const int32_t a[3],const int32_t b[3]){
    return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];
}

static inline void penc_settle(PencMotion *m,int64_t until){
    memset(m,0,sizeof *m);
    m->ready=until;
}

// Ignore isolated spikes. Count the outward acceleration once and use
// the opposing impulse to re-arm the next stroke, even during the guard.
static inline bool penc_motion_sample(PencMotion *m,const int16_t raw[3],int64_t now){
    int32_t a[3],v[3];
    for(int k=0;k<3;++k)a[k]=raw[k]/8;
    if(!m->primed || now-m->last_sample>48000){
        int64_t until=m->ready>now+60000?m->ready:now+60000;
        if(m->peak2 && until<m->stroke+PENC_MIN_STROKE_US)until=m->stroke+PENC_MIN_STROKE_US;
        penc_settle(m,until);
        m->primed=true;
    }
    m->last_sample=now;
    if(now<m->ready){
        for(int k=0;k<3;++k)m->gravity[k]=a[k];
        return false;
    }
    for(int k=0;k<3;++k){
        v[k]=a[k]-m->gravity[k];
        m->gravity[k]+=v[k]/(m->peak2?96:16);
    }
    int32_t v2=penc_dot(v,v),prior2=penc_dot(m->prev,m->prev);
    int32_t pair=penc_dot(v,m->prev);
    for(int k=0;k<3;++k)m->prev[k]=v[k];
    const int64_t elapsed=now-m->stroke;
    // After a real pause the next shake may start in either direction.
    if(m->peak2 && elapsed>=430000 && now-m->last_motion>=200000){
        m->peak2=0;
        m->return2=0;
    }
    if(v2>=255*255)m->last_motion=now;
    // After the small rebound has died away the next impulse may be
    // lighter. Do not keep the player locked to the previous peak.
    if(m->return2 && m->recoil2 && v2<m->recoil2/6)m->allow_soft=true;
    if(v2<255*255 || prior2<255*255 || pair<=0)return false;
    if(m->peak2){
        int32_t projection=penc_dot(v,m->axis);
        bool aligned=4*(int64_t)projection*projection>=(int64_t)m->peak2*v2;
        if(projection<0 && aligned && elapsed>=32000 && v2>m->return2){
            m->return2=v2;
            m->reverse=now;
        }
        // Track the strength of the first impulse to reject a smaller
        // recoil or a rattle of the housing before a fast second shake.
        if(elapsed<56000 && !m->return2 && aligned && projection>0 && v2>m->peak2){
            for(int k=0;k<3;++k)m->axis[k]=v[k];
            m->peak2=v2;
        }
        if(!m->return2 || !aligned || projection<=0)return false;
        // If the next impulse starts after a full cycle estimated from
        // the return peak, accept a change in strength even without a
        // rebound. Otherwise reject early weak echoes of a hard stroke.
        if(!m->recoil2 && now-m->reverse>=m->reverse-m->stroke)m->allow_soft=true;
        if(!m->allow_soft && v2<m->peak2/5 && v2<1480*1480){
            if(v2>m->recoil2)m->recoil2=v2;
            return false;
        }
        if(elapsed<PENC_MIN_STROKE_US)return false;
    }
    // A slow change of orientation leaves the absolute magnitude near 1 g.
    int32_t total=penc_dot(a,a);
    if((total>=952*952 && total<=1096*1096) || v2<512*512 || prior2<384*384)return false;
    m->stroke=now;
    m->return2=m->recoil2=0;
    m->allow_soft=false;
    m->peak2=v2;
    for(int k=0;k<3;++k)m->axis[k]=v[k];
    return true;
}
