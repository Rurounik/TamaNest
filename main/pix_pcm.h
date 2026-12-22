// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include "pix_machine.h"

// PIX3 · 32 kHz mono. The emulation thread publishes complete runs and
// never moves the codec cursor. The codec alone owns all filter state.
// Five guest steps prime the output. A stalled stream restarts with
// a little more reserve. Never resample a note to make up lost time.
enum { PX_PCM_CAP=8192, PX_PCM_START=2048, PX_PCM_RESTART=2304, PX_RAMP=32,
       PX_BLOCK=256, PX_MAX_HOLD=2560, PX_REST=1024, PX_BOOST=3200 };
typedef struct { float z1,z2; } PxBiquad;
typedef struct { PxBiquad high,cut,ring,low; } PxVoice;
typedef struct {
    int16_t data[PX_PCM_CAP];
    uint32_t read,write,flush,epoch,seen;
    uint32_t underruns,audible_gaps,dropped;
    unsigned prime,quiet,ramp;
    int last;
    // Latest PWM snapshot. Only the producer writes it. A reader takes
    // a private copy on starvation, without touching the Sonix machine.
    uint32_t tag;
    PixPulse tail;
    PixPulse sustained;
    unsigned held,boost;
    uint32_t extended,restored,pressure;
    bool playing,low;
    unsigned mode;
    PxVoice voice;
} PxPcm;
static inline void px_pcm_clear(PxPcm *q) {
    __atomic_store_n(&q->flush,__atomic_load_n(&q->write,__ATOMIC_ACQUIRE),__ATOMIC_RELEASE);
    __atomic_add_fetch(&q->epoch,1,__ATOMIC_RELEASE);
}
static inline unsigned px_pcm_fill(const PxPcm *q) {
    uint32_t r=__atomic_load_n(&q->read,__ATOMIC_ACQUIRE);
    uint32_t n=__atomic_load_n(&q->write,__ATOMIC_ACQUIRE)-r;
    return n>PX_PCM_CAP ? PX_PCM_CAP : n;
}
static inline unsigned px_pcm_push(PxPcm *q,const int16_t *p,unsigned n,PixPulse pulse) {
    const uint32_t w=__atomic_load_n(&q->write,__ATOMIC_RELAXED);
    const uint32_t used=w-__atomic_load_n(&q->read,__ATOMIC_ACQUIRE);
    const unsigned room=used<PX_PCM_CAP?PX_PCM_CAP-used:0;
    if(n>room) {
        __atomic_add_fetch(&q->dropped,n-room,__ATOMIC_RELAXED);
        n=room;pulse=(PixPulse){0};
    }
    if(!n)return 0;
    if(pulse.period && (!pulse.step || pulse.step>65536 || pulse.period<pulse.step ||
                        pulse.period>256u*pulse.step || pulse.edge>=pulse.period))
        pulse=(PixPulse){0};
    const unsigned pos=w&(PX_PCM_CAP-1),a=n>PX_PCM_CAP-pos?PX_PCM_CAP-pos:n;
    memcpy(q->data+pos,p,a*sizeof *p);
    if(n>a)memcpy(q->data,p+a,(n-a)*sizeof *p);
    // Invalidate the old tag before replacing the payload. w+1 cannot
    // identify a published packet while this writer owns the new slot.
    __atomic_store_n(&q->tag,w+1,__ATOMIC_SEQ_CST);
    if(pulse.period){
        __atomic_store_n(&q->tail.edge,pulse.edge,__ATOMIC_SEQ_CST);
        __atomic_store_n(&q->tail.phase,pulse.phase,__ATOMIC_SEQ_CST);
    }
    __atomic_store_n(&q->tail.step,pulse.step,__ATOMIC_SEQ_CST);
    __atomic_store_n(&q->tail.period,pulse.period,__ATOMIC_SEQ_CST);
    __atomic_store_n(&q->tag,w+n,__ATOMIC_SEQ_CST);
    __atomic_store_n(&q->write,w+n,__ATOMIC_RELEASE);
    return n;
}
// The producer knows how much time is left in a menu tick. Never cut a
// note or borrow from an already low reserve. Only zeros which correspond
// to the saved wall time may be omitted. Keep ordinary gameplay untouched.
static inline unsigned px_menu_credit(const int16_t *pcm,unsigned n,PixPulse tail,
                                      unsigned fill,unsigned spare,unsigned *skip) {
    *skip=0;
    if(!spare || !n || fill<1280 || fill>PX_BOOST+PX_BLOCK || tail.period)return 0;
    for(unsigned i=0;i<n;i++)if(pcm[i])return 0;
    if(fill>=PX_PCM_START)*skip=n*spare/1000000u;
    return spare;
}
static inline unsigned px_pcm_write(PxPcm *q,const int16_t *p,unsigned n) {
    return px_pcm_push(q,p,n,(PixPulse){0});
}
static inline PixPulse px_tail_at(const PxPcm *q,uint32_t end) {
    if(__atomic_load_n(&q->tag,__ATOMIC_SEQ_CST)!=end)return (PixPulse){0};
    PixPulse v;
    v.period=__atomic_load_n(&q->tail.period,__ATOMIC_SEQ_CST);
    v.edge=__atomic_load_n(&q->tail.edge,__ATOMIC_SEQ_CST);
    v.phase=__atomic_load_n(&q->tail.phase,__ATOMIC_SEQ_CST);
    v.step=__atomic_load_n(&q->tail.step,__ATOMIC_SEQ_CST);
    if(__atomic_load_n(&q->tag,__ATOMIC_SEQ_CST)!=end)return (PixPulse){0};
    return v;
}
static inline bool px_leading_rest(const PxPcm *q,uint32_t r,unsigned n) {
    for(unsigned i=0;i<n;i++)if(q->data[(r+i)&(PX_PCM_CAP-1)])return false;
    return true;
}
// Finish at the nearest sample to an integral number of PWM cycles.
// This returns the codec to the original packet phase without deleting a
// sample or changing pitch. All products fit in 32 bits for this codec.
static inline unsigned px_complete_cycle(const PxPcm *q){
    const PixPulse *v=&q->sustained;
    unsigned phase=q->held*v->step%v->period;
    if(phase<=v->step/2)return 0;
    return (v->period-phase+v->step/2)/v->step;
}
static inline void px_extend(PxPcm *q,int16_t *out,unsigned n){
    pix_audio_continue(&q->sustained,q->held,out,n);
    q->held+=n;
    __atomic_add_fetch(&q->extended,n,__ATOMIC_RELAXED);
}
static inline unsigned px_pcm_read(PxPcm *q,int16_t *out,unsigned count,int volume) {
    uint32_t r=__atomic_load_n(&q->read,__ATOMIC_RELAXED);
    const uint32_t epoch=__atomic_load_n(&q->epoch,__ATOMIC_ACQUIRE);
    if(epoch!=q->seen) {
        const uint32_t skip=__atomic_load_n(&q->flush,__ATOMIC_ACQUIRE)-r;
        if(skip<=PX_PCM_CAP)r+=skip;
        q->seen=epoch;q->playing=false;q->prime=PX_PCM_START;
        q->voice=(PxVoice){0};q->last=0;q->quiet=0;q->ramp=0;
        q->held=q->boost=0;q->low=false;
        __atomic_store_n(&q->pressure,0,__ATOMIC_RELAXED);
    }
    unsigned avail=__atomic_load_n(&q->write,__ATOMIC_ACQUIRE)-r;
    if(!q->playing && avail>=(q->prime?q->prime:PX_PCM_START)) {
        q->playing=true;
        // The amplifier needs time to wake. Drop only excess leading zeros
        // from that interval, keeping all samples starting at the first note.
        while(avail>PX_PCM_RESTART && !q->data[r&(PX_PCM_CAP-1)]){r++;avail--;}
    }
    const bool guard=q->playing && count==PX_BLOCK;
    unsigned n=0;
    if(!guard)q->held=0;
    if(guard){
        if(q->boost)q->boost--;
        // Rebuild on a long rest after an expensive tick, before the
        // first actual underrun. The worker never changes the codec cursor.
        if(__atomic_load_n(&q->pressure,__ATOMIC_RELAXED) &&
           __atomic_exchange_n(&q->pressure,0,__ATOMIC_RELAXED) && q->boost<96)q->boost=96;
        if(avail<1024)q->boost=250;  // two seconds after pressure
        // Preserve short musical rests. In longer silence build a small
        // reserve after a slow frame and give it back after recovery.
        // Do not wait on a buffered button beep that can already play.
        if(!q->held && q->quiet>=160){
            unsigned target=q->boost?PX_BOOST:PX_PCM_START;
            bool long_rest=q->quiet>=PX_REST;
            if(avail<count || (long_rest && avail+count<target &&
                (avail<1280 || px_leading_rest(q,r,count)))){
                if(avail<count && !q->low){
                    __atomic_add_fetch(&q->underruns,1,__ATOMIC_RELAXED);
                    q->low=true;
                }
                memset(out,0,count*sizeof *out);
                __atomic_store_n(&q->read,r,__ATOMIC_RELEASE);
                return count;
            }
            if(q->quiet>=2*PX_REST && avail>target+3*count &&
               px_leading_rest(q,r,2*count)){
                r+=count;avail-=count;
                __atomic_add_fetch(&q->restored,count,__ATOMIC_RELAXED);
            }
        }
        if(q->held && avail){
            n=px_complete_cycle(q);
            if(n>count)n=count;
            if(n>PX_MAX_HOLD-q->held)n=PX_MAX_HOLD-q->held;
            if(n)px_extend(q,out,n);
            q->held=0;
        }
    }
    unsigned take=!q->playing ? 0 : avail<count-n ? avail : count-n;
    const unsigned pos=r&(PX_PCM_CAP-1),a=take<PX_PCM_CAP-pos?take:PX_PCM_CAP-pos;
    if(a)memcpy(out+n,q->data+pos,a*sizeof *out);
    if(take>a)memcpy(out+n+a,q->data,(take-a)*sizeof *out);
    r+=take;n+=take;
    if(n<count && q->playing) {
        if(!q->low)__atomic_add_fetch(&q->underruns,1,__ATOMIC_RELAXED);
        q->low=true;
        if(guard){
            if(!q->held)q->sustained=px_tail_at(q,r);
            if(q->sustained.period){
                unsigned cover=count-n;
                if(cover>PX_MAX_HOLD-q->held)cover=PX_MAX_HOLD-q->held;
                if(cover)px_extend(q,out+n,cover);
                n+=cover;
            }else if(q->sustained.step || (n && !out[n-1]) || (!n && q->quiet)){
                // The note ended. Let the filter decay on zeros instead of
                // muting the rest of this block or restarting an old tone.
                memset(out+n,0,(count-n)*sizeof *out);n=count;
            }
        }
        if(n<count){
            q->playing=false;q->prime=PX_PCM_RESTART;q->held=0;
        }
    }else if(take)q->low=false;
    if(n<count)memset(out+n,0,(count-n)*sizeof *out);
    __atomic_store_n(&q->read,r,__ATOMIC_RELEASE);
    if(volume!=100)for(unsigned i=0;i<n;i++)out[i]=(int16_t)((int32_t)out[i]*volume/100);
    return n;
}

// 32 kHz biquads, transposed direct form II. The Sonix pin spends most
// of a cycle low. Keep the period and duty cycle, but model the piezo's
// resonance and roll off the sharpest harmonics before the amplifier.
static inline float px_bq(PxBiquad *f,float x,float b0,float b1,float b2,float a1,float a2) {
    float y=b0*x+f->z1;
    f->z1=b1*x-a1*y+f->z2;
    f->z2=b2*x-a2*y;
    return y;
}
static inline int px_filter(PxVoice *f, int x) {
    // 1.25 kHz high pass, a shallow 3.25 kHz cut, 4.83 kHz resonance,
    // 7.15 kHz low pass. Keep some direct signal for the lower notes.
    float v=px_bq(&f->high,(float)x,.84109372f,-1.68218744f,.84109372f,-1.65659747f,.70777742f);
    v=px_bq(&f->cut,v,.97121394f,-1.43860521f,.81986140f,-1.43860521f,.79107534f);
    float ring=px_bq(&f->ring,v,.16208896f,0,-.16208896f,-.97702033f,.67582208f);
    v=px_bq(&f->low,v*.48f+ring*.98f,.24317386f,.48634771f,.24317386f,-.19377861f,.16647403f);
    v*=1.55f;
    return v>30000.f?30000:v< -30000.f?-30000:(int)v;
}
// Share the PIX3 timer bridge for all four voices. Apply gain after
// filtering to keep the timbre independent of the volume setting.
static inline int px_voice(PxVoice *f,int x,unsigned mode) {
    if(mode==0)return x;
    if(mode==3)return px_filter(f,x);
    // Unity-DC Butterworth low passes at 3.2 and 6.4 kHz (Fs 32 kHz).
    // Enhanced keeps the leading edge without a narrow piezo resonance.
    float v=mode==1
        ? px_bq(&f->low,(float)x,.06745527f,.13491055f,.06745527f,-1.14298050f,.41280160f)
        : px_bq(&f->low,(float)x,.20657208f,.41314417f,.20657208f,-.36952738f,.19581571f)*1.52f;
    return v>30000.f?30000:v< -30000.f?-30000:(int)v;
}
static inline unsigned px_pcm_play_mode(PxPcm *q,int16_t *out,unsigned count,int volume,unsigned mode) {
    const bool was_playing=q->playing;
    const uint32_t epoch=q->seen;
    unsigned n=px_pcm_read(q,out,count,100);
    bool gap=was_playing && epoch==q->seen && n<count;
    unsigned ramp=q->ramp, quiet=q->quiet;
    int last=q->last;
    PxVoice filter=mode==q->mode?q->voice:(PxVoice){0};
    q->mode=mode;
    for(unsigned i=0;i<n;i++) {
        // Avoid spending FPU time on silent blocks. Let the filters ring
        // down for 5 ms before clearing state to avoid subnormal values.
        if(out[i]) quiet=0;
        else if(quiet<2*PX_REST && ++quiet==160)filter=(PxVoice){0};
        int a=quiet>=160?0:px_voice(&filter,out[i],mode);
        if(ramp){a=a*(int)(PX_RAMP-ramp)/PX_RAMP;ramp--;}
        out[i]=(int16_t)(a*volume/100);
        last=out[i];
    }
    if(gap) {
        if(quiet<160 && volume)__atomic_add_fetch(&q->audible_gaps,1,__ATOMIC_RELAXED);
        // If the last block ended exactly at the underrun we still have
        // its final sample. Ramp down in the missing region only.
        unsigned len=count-n<PX_RAMP?count-n:PX_RAMP;
        for(unsigned i=0;i<len;i++)out[n+i]=(int16_t)(last*(int)(len-i-1)/(int)len);
        filter=(PxVoice){0};ramp=PX_RAMP;last=0;quiet=160;
    }
    q->ramp=ramp;q->quiet=quiet;q->voice=filter;q->last=last;
    return n;
}

static inline unsigned px_pcm_play(PxPcm *q,int16_t *out,unsigned count,int volume) {
    return px_pcm_play_mode(q,out,count,volume,2);
}
