// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "dmc.h"
#include "classic/classic_audio.h"   /* (TamaNest: our copy of the same file) */

/* Acoustic fits from the two reference recordings, not samples or songs.
 * Each row contains relative amplitudes at f, 2f ... 9f. Interpolate in
 * between. Low notes outside the recordings use estimated responses.
 * Keep even partials: e.g. the DMC 2092 Hz tone also radiates at 4184 Hz.
 * The PenC response is independent of Xros sequencer addresses. */
typedef struct { uint16_t hz; uint8_t gain[9]; } DmcResponse;
static const DmcResponse dc_color_curve[]={
    {130,{30,6,33,8,21,7,26,8,18}}, {523,{45,8,55,9,14,12,36,18,8}},
    {1174,{43,3,19,0,3,6,34,9,5}}, {1396,{48,8,85,3,21,5,13}},
    {1660,{170,12,54,30,24,8,6}}, {2092,{151,120,27,48,15,7,5}},
    {2348,{68,48,76,19,7,10}}, {2792,{17,34,85,24,8}},
    {3320,{95,60,27,4}}, {3948,{120,54,13}}, {4183,{85,5}}, {7895,{60}}
};
static const DmcResponse dc_penc_curve[]={
    {130,{29,6,38,7,25,8,30,7,14}}, {523,{46,5,55,8,27,6,34,12,8}},
    {1396,{52,4,74,2,24,6,12}}, {2092,{118,106,22,37,11,6,3}},
    {2792,{38,1,43,1,1}}, {3134,{190,30,76,13}}, {3320,{120,30,54,3}},
    {3948,{107,54,5}}, {4183,{170,12,4}}, {4696,{107,3}}, {4974,{95,13,2}},
    {5271,{151,13}}, {5583,{190,3}}, {5915,{151,3}}, {6268,{120,5}},
    {6641,{135,9}}, {7034,{95,1}}, {7454,{215,3}}, {7895,{54}}
};
// GPCE200A Nano. The two isolated prompts in the recording are
// fundamental-dominant, with the third partial about 23 and 27 dB down.
// The shoulders are interpolated estimates. No recorded audio is stored.
enum { DC_NANO_PROFILE=1u<<18 };
static const DmcResponse dc_nano_curve[]={
    {500,{44,1,20,0,28,0,16}}, {1046,{92,2,33,0,8,0,4}},
    {1320,{112,1,20,0,7,0,3}}, {2100,{130,1,16,0,6}},
    {2650,{156,1,14,0,3}}, {2970,{176,0,12}}, {3150,{216,0,9}},
    {3950,{139,0,6}}, {5300,{94}}, {8000,{54}}
};
typedef struct {
    uint32_t voice, phase, step;
    int env, fade, last, anchor;
    int16_t wave[129];
} DmcPiezo;

static inline void dc_piezo_prepare(DmcPiezo *s,uint32_t voice,unsigned rate){
    const unsigned nominal=voice & 65535u;
    const bool pend=(voice & DMC_TONE_PENC)!=0;
    const bool nano=(voice & DC_NANO_PROFILE)!=0;
    // Measured Nano unit runs about 0.4% above the nominal PWM pitch.
    // Trim the oscillator once per tone, never the game or envelope clock.
    const unsigned hz=nano ? nominal+(nominal+125)/250 : nominal;
    const DmcResponse *p=nano ? dc_nano_curve : pend ? dc_penc_curve : dc_color_curve;
    const unsigned count=(nano ? sizeof dc_nano_curve : pend ? sizeof dc_penc_curve : sizeof dc_color_curve)/sizeof(*p);
    unsigned hi=0;
    while(hi+1<count && p[hi].hz<hz)hi++;
    const unsigned lo=hi && p[hi].hz>hz ? hi-1 : hi;
    const int frac=lo==hi ? 0 : (int)((hz-p[lo].hz)*256u)/(p[hi].hz-p[lo].hz);
    int gains[9],sum=0;
    unsigned n=0;
    while(n<9 && (n+1)*hz<=rate*45u/100u){
        int g=(p[lo].gain[n]*(256-frac)+p[hi].gain[n]*frac+128)/256;
        sum+=g;
        gains[n++]=g;
    }
    // Only rebuild on a new pitch or timbre. The single-cycle table fits
    // in internal RAM. Saturation is prevented even with all partials in phase.
    const int divisor=sum>384 ? sum : 384;
    for(unsigned i=0;i<128;i++){
        int32_t y=0;
        for(unsigned k=0;k<n;k++)y+=gains[k]*cl_audio_sine[(i*(k+1))&127u];
        s->wave[i]=(int16_t)(y/divisor);
    }
    s->wave[128]=s->wave[0];
    s->step=(uint32_t)(((uint64_t)hz<<32)/rate);
    s->voice=voice;
    s->anchor=s->last;
    s->fade=s->env ? 16 : 0;
}
static inline int16_t dc_piezo_sample(DmcPiezo *s,uint32_t voice,unsigned rate,int amp){
    const unsigned hz=voice & 65535u;
    if(hz>40 && hz<=12000 && hz<rate/2u){
        if(voice!=s->voice)dc_piezo_prepare(s,voice,rate);
        if(s->env<256)s->env+=8;
    }else{
        if(!s->env)return 0;
        s->env-=8;
        if(!s->env){s->phase=0;s->last=s->fade=0;return 0;}
    }
    const unsigned i=s->phase>>25;
    const int w=(int)((s->phase>>17)&255);
    s->phase+=s->step;
    int x=(s->wave[i]*(256-w)+s->wave[i+1]*w)/256;
    if(s->fade){
        x=(s->anchor*s->fade+x*(16-s->fade))/16;
        s->fade--;
    }
    s->last=x;
    // Keep the low native PenC level during the release as well.
    if(s->voice & DMC_TONE_SOFT)amp/=2;
    // 1 ms edges at 32 kHz. amp <= 10000 at 100% volume.
    return (int16_t)(((x*s->env)/256)*(amp*3)/32768);
}
