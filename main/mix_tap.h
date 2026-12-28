#pragma once
#include <stdint.h>
#include <stdbool.h>

/* Speaker task only. Learn the four notes and rests of the native accept
 * cue before the UART opens. On the hearts screen the two attacks and
 * intervening release must match before the DAC can finish this same cue
 * at its recorded pace. Never invent a tap if the ROM stays silent. */
typedef struct {
    uint64_t origin;
    uint16_t pitch[4], edge[8], sample;
    uint8_t count, match, play;
    bool valid;
} MixTap;

static inline void mix_tap_learn(MixTap *t,uint64_t ns,uint32_t hz)
{
    static const uint16_t signature[4]={659,1046,1318,1567};
    if (hz==signature[0]) {
        t->origin=ns;
        t->count=0;
        t->valid=false;
    }
    unsigned k=t->count;
    if (k>=8 || hz!=((k&1) ? 0u : signature[k/2]) || ns<t->origin || ns-t->origin>130000000ULL) {
        t->count=0;
        t->valid=false;
        return;
    }
    unsigned sample=(unsigned)(((ns-t->origin)*AUDIO_RATE+500000000ULL)/1000000000ULL);
    if (k) {
        unsigned ms=(sample-t->edge[k-1])*1000u/AUDIO_RATE;
        if ((k&1) ? (ms<20 || ms>26) : (ms<5 || ms>11)) {
            t->count=0;
            return;
        }
    }
    if (!(k&1)) t->pitch[k/2]=(uint16_t)hz;
    t->edge[k]=(uint16_t)sample;
    t->valid=++t->count==8;
}

static inline bool mix_tap_match(const MixTap *t,unsigned k,uint64_t start,const ToneEvt *e)
{
    if (k>=8 || e->hz!=((k&1) ? 0u : t->pitch[k/2]) || e->ns<start) return false;
    uint64_t dt=e->ns-start, target=(uint64_t)t->edge[k]*1000000000ULL/AUDIO_RATE;
    return dt<=target+3000000ULL && dt+3000000ULL>=target;
}

/* Read a coherent prefix on the consumer side before releasing the slot.
 * A different melody immediately takes over. Matching events are consumed
 * once, even if the game resumes after the DAC finished the cue. */
static inline bool mix_tap_event(MixTap *t,const ToneEvt *q,uint32_t tail,uint32_t head)
{
    const ToneEvt *e=&q[tail&(TONE_Q-1)];
    if (t->match) {
        if (mix_tap_match(t,t->match,t->origin,e)) {
            if (++t->match==8) t->match=0;
            return true;
        }
        t->match=0;
        t->play=0;
    }
    if (!t->valid || !e->hz || head-tail<3 || head-tail>TONE_Q ||
        e->ns<t->origin || e->ns-t->origin>15000000000ULL) return false;
    for (unsigned i=0;i<3;i++)
        if (!mix_tap_match(t,i,e->ns,&q[(tail+i)&(TONE_Q-1)])) return false;
    t->origin=e->ns;
    t->valid=false;
    t->sample=0;
    t->play=t->match=1;
    return true;
}

static inline uint32_t mix_tap_sample(MixTap *t)
{
    unsigned k=t->play;
    uint32_t hz=(k&1) ? t->pitch[k/2] : 0;
    if (++t->sample>=t->edge[k]) t->play=(k==7) ? 0 : k+1;
    return hz;
}
