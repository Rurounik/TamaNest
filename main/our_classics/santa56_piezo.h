/* Santaclautchi R56. Narrow-band piezo model for 32 kHz PCM.
 * Primary peaks and relative partials estimated from the uploaded guide.
 * Input is a symbolic tone from the guest, never a waveform or clip.
 * Eight non-musical bytes in the ROM header protect profile selection.
 */
#ifndef TN_SANTA_56_PIEZO_H
#define TN_SANTA_56_PIEZO_H
#include <stdint.h>
#define S56_TAG 0x5356a000u
static inline int s56_is_code(uint32_t x) {
    return ((x & 0xfffffff0u) == (S56_TAG | 0x40u) && (x & 15u)>=1 && (x & 15u)<=5) || ((x & 0xfffffff0u) == S56_TAG && (x & 15u) >= 1 && (x & 15u) <= 14) || ((x & 0xfffffff0u) == (S56_TAG | 0x10u) && (x & 15u)) || x==(S56_TAG | 0x21u) || ((x & 0xfffffff0u) == (S56_TAG | 0x30u) && (x & 15u)>=1 && (x & 15u)<=13);
}
static inline int s56_rom(const uint8_t *rom, uint32_t len) {
    if (!rom || len != 131072u) return 0;
    const uint8_t *p = rom + 0x1fff0u;
    return p[0]==0 && p[1]==0x56 && p[2]==0 && (p[3]==53 || p[3]==54) &&
           p[4]==5 && p[5]==0xa5 && p[6]==10 && p[7]==0x5a;
}
static inline uint32_t s56_tag(int enabled, unsigned sd, unsigned live, uint32_t native_hz) {
    if (!enabled || !live || !(sd&15u)) return native_hz;
    if ((sd&0xf0u)==0xe0u && (sd&15u)<=5) return S56_TAG | 0x40u | (sd&15u);
    if ((sd&0xf0u)==0xd0u && (sd&15u)<=13) return S56_TAG | 0x30u | (sd&15u);
    if (sd==0xc1u) return S56_TAG | 0x21u;
    if ((sd&0xf0u)==0xb0u) return S56_TAG | 0x10u | (sd&15u);
    if ((sd&0xf0u)==0xa0u && (sd&15u)<=14) return S56_TAG | (sd&15u);
    return native_hz;
}
/* Host-only modes; stored independently for Santa. */
enum { S56_ORIGINAL=0, S56_FILTERED=1, S56_ENHANCED=2, S56_MODE_COUNT=3 };
#define S56_PARTIALS 6u
#define S56_PEAK 25500u
#define S56_CODEC_VOLUME 88
#define S56_EDGE 48u
#define S56_XFADE 24u
#define S56_CHIMNEY_PULSE 0x21u
#define S56_CHIMNEY_EDGE 128u /* 4 ms at 32 kHz; only C1 movement cue */
typedef struct { uint32_t phase[S56_PARTIALS], step[S56_PARTIALS]; uint16_t level[S56_PARTIALS]; } s56_voice;
typedef struct { s56_voice v, old; unsigned tone, env, mode, fade; } s56_osc;
typedef struct { uint32_t step[3]; uint8_t gain[3]; } s56_note;
static const s56_note s56_notes[15]={
    {{0u,0u,0u},{0,0,0}}, /* 0 Hz */
    {{901406261u,450703131u,1352109392u},{228,6,4}}, /* 6716 Hz */
    {{1166352056u,583176028u,0u},{227,45,0}}, /* 8690 Hz */
    {{1048911544u,699274363u,349637181u},{200,33,6}}, /* 7815 Hz */
    {{1100048499u,825036374u,550024249u},{176,78,5}}, /* 8196 Hz */
    {{659143262u,1318286524u,823828414u},{97,33,10}}, /* 4911 Hz */
    {{881676255u,440771019u,0u},{213,5,0}}, /* 6569 Hz */
    {{978715673u,1223394591u,734036754u},{117,29,24}}, /* 7292 Hz */
    {{621830734u,1243661468u,0u},{88,44,0}}, /* 4633 Hz */
    {{798327046u,1596654092u,0u},{161,34,0}}, /* 5948 Hz */
    {{831076172u,1246614258u,415538086u},{214,26,11}}, /* 6192 Hz */
    {{1033476506u,775107379u,1291845632u},{122,35,18}}, /* 7700 Hz */
    {{700079669u,1400159338u,0u},{100,32,0}}, /* 5216 Hz */
    {{739808117u,1479616233u,0u},{123,109,0}}, /* 5512 Hz */
    {{1119912722u,839934542u,559956361u},{177,49,9}}, /* 8344 Hz */
};
/* R58 chimney-only spectral profiles, 32 kHz. Measured partials, not sampled audio. */
typedef struct {uint32_t step[5]; uint8_t gain[5];} s58_note;
static const s58_note s58_notes[16]={
    {{0,0,0,0,0},{0,0,0,0,0}},
    {{1370363003u,1096290402u,822217802u,1918508204u,1644435603u},{46,38,31,21,15}}, /* 1: 10210, 8168, 6126, 14294, 12252 */
    {{1162057089u,1743085634u,581028545u,0u,0u},{117,64,8,0,0}}, /* 2: 8658, 12987, 4329 */
    {{1239366500u,1859049751u,619683250u,0u,0u},{92,84,13,0,0}}, /* 3: 9234, 13851, 4617 */
    {{1313454686u,1970182029u,656727343u,0u,0u},{65,100,34,0,0}}, /* 4: 9786, 14679, 4893 */
    {{1796101636u,898050818u,0u,0u,0u},{85,62,0,0,0}}, /* 5: 13382, 6691 */
    {{1241782419u,2069637366u,827854946u,1655709893u,413927473u},{80,46,37,11,5}}, /* 6: 9252, 15420, 6168, 12336, 3084 */
    {{1286476923u,1543772307u,2058363077u,1801067692u,771886154u},{30,18,9,8,6}}, /* 7: 9585, 11502, 15336, 13419, 5751 */
    {{1589674770u,794837385u,0u,0u,0u},{50,40,0,0,0}}, /* 8: 11844, 5922 */
    {{1394253758u,2091380638u,697126879u,0u,0u},{42,25,21,0,0}}, /* 9: 10388, 15582, 5194 */
    {{872146797u,1162862395u,2035009192u,1453577994u,1744293593u},{90,43,25,23,7}}, /* 10: 6498, 8664, 15162, 10830, 12996 */
    {{1102061765u,1469415686u,734707843u,1836769608u,0u},{25,21,19,8,0}}, /* 11: 8211, 10948, 5474, 13685 */
    {{1318689178u,879126118u,1758252237u,439563059u,0u},{76,71,22,3,0}}, /* 12: 9825, 6550, 13100, 3275 */
    {{1176552604u,1960921006u,784368402u,1568736805u,0u},{55,48,26,22,0}}, /* 13: 8766, 14610, 5844, 11688 */
    {{1473442218u,736721109u,0u,0u,0u},{73,26,0,0,0}}, /* 14: 10978, 5489 */
    {{1220039148u,1952062636u,732023489u,1708054807u,1464046977u},{40,28,10,6,6}}, /* 15: 9090, 14544, 5454, 12726, 10908 */
};
/* R59: loss and startup measured profiles, 32 kHz. */
static const s58_note s59_notes[16]={
    {{0u,0u,0u,0u,0u},{0,0,0,0,0}},
    {{737123762u,1474247524u,0u,0u,0u},{86,78,0,0,0}},
    {{903016874u,1806033748u,0u,0u,0u},{116,5,0,0,0}},
    {{850403525u,1700807049u,0u,0u,0u},{114,10,0,0,0}},
    {{905969664u,1811939328u,0u,0u,0u},{88,172,0,0,0}},
    {{1171318112u,1756910060u,585591947u,0u,0u},{155,67,10,0,0}},
    {{1103269724u,827452293u,1930722017u,1379087155u,0u},{132,48,24,19,0}},
    {{662364488u,1324728975u,1987093463u,0u,0u},{65,96,73,0,0}},
    {{802085143u,1604170285u,0u,0u,0u},{86,124,0,0,0}},
    {{1038845215u,1298556518u,1817979126u,779133911u,0u},{105,65,38,34,0}},
    {{744505737u,1489011474u,0u,0u,0u},{60,162,0,0,0}},
    {{1125147214u,1800262386u,900064084u,1350230344u,0u},{145,32,20,11,0}},
    {{1162996613u,1744562029u,581565415u,0u,0u},{110,23,9,0,0}},
    {{697663750u,1395327500u,0u,0u,0u},{100,61,0,0,0}},
    {{0u,0u,0u,0u,0u},{0,0,0,0,0}},
    {{0u,0u,0u,0u,0u},{0,0,0,0,0}},
};
/* R60 measured navigation/confirmation, separate from A/B/D events. */
static const s58_note s60_notes[6]={
    {{0u,0u,0u,0u,0u},{0,0,0,0,0}},
    {{903687963u,1807375925u,0u,0u,0u},{145,95,0,0,0}},
    {{1168231105u,1752346657u,584115552u,0u,0u},{126,136,40,0,0}},
    {{1050119504u,700079669u,1400159338u,1750199173u,350039835u},{155,48,22,15,7}},
    {{1100853805u,825640354u,1926494159u,1651280708u,550426903u},{155,60,30,21,7}},
    {{660351222u,1981053665u,1320702444u,0u,0u},{92,112,12,0,0}},
};
static const int16_t s56_wave[256]={
    0,804,1608,2410,3212,4011,4808,5602,6393,7179,7962,8739,9512,10278,11039,11793,
    12539,13279,14010,14732,15446,16151,16846,17530,18204,18868,19519,20159,20787,21403,22005,22594,
    23170,23731,24279,24811,25329,25832,26319,26790,27245,27683,28105,28510,28898,29268,29621,29956,
    30273,30571,30852,31113,31356,31580,31785,31971,32137,32285,32412,32521,32609,32678,32728,32757,
    32767,32757,32728,32678,32609,32521,32412,32285,32137,31971,31785,31580,31356,31113,30852,30571,
    30273,29956,29621,29268,28898,28510,28105,27683,27245,26790,26319,25832,25329,24811,24279,23731,
    23170,22594,22005,21403,20787,20159,19519,18868,18204,17530,16846,16151,15446,14732,14010,13279,
    12539,11793,11039,10278,9512,8739,7962,7179,6393,5602,4808,4011,3212,2410,1608,804,
    0,-804,-1608,-2410,-3212,-4011,-4808,-5602,-6393,-7179,-7962,-8739,-9512,-10278,-11039,-11793,
    -12539,-13279,-14010,-14732,-15446,-16151,-16846,-17530,-18204,-18868,-19519,-20159,-20787,-21403,-22005,-22594,
    -23170,-23731,-24279,-24811,-25329,-25832,-26319,-26790,-27245,-27683,-28105,-28510,-28898,-29268,-29621,-29956,
    -30273,-30571,-30852,-31113,-31356,-31580,-31785,-31971,-32137,-32285,-32412,-32521,-32609,-32678,-32728,-32757,
    -32767,-32757,-32728,-32678,-32609,-32521,-32412,-32285,-32137,-31971,-31785,-31580,-31356,-31113,-30852,-30571,
    -30273,-29956,-29621,-29268,-28898,-28510,-28105,-27683,-27245,-26790,-26319,-25832,-25329,-24811,-24279,-23731,
    -23170,-22594,-22005,-21403,-20787,-20159,-19519,-18868,-18204,-17530,-16846,-16151,-15446,-14732,-14010,-13279,
    -12539,-11793,-11039,-10278,-9512,-8739,-7962,-7179,-6393,-5602,-4808,-4011,-3212,-2410,-1608,-804,
};
/* Output voicing for the LCD154 speaker, not a new guest tone table.
 * Original: retain every measured frequency; tame extreme treble and lift
 * existing lower partials. Filtered: softer spectral balance. Enhanced:
 * add a quiet lower octave of the strongest high partial, for projection.
 * Gain is calculated only on note/profile changes. All voices have a strict
 * sum-of-amplitudes bound; no PCM clipping, no sample-by-sample AGC.
 */
static inline uint32_t s56_isqrt(uint64_t x) {
    uint64_t r=0, bit=1ULL<<62;
    while(bit>x)bit>>=2;
    while(bit){if(x>=r+bit){x-=r+bit;r=(r>>1)+bit;}else r>>=1;bit>>=2;}
    return (uint32_t)r;
}
static inline unsigned s56_hz(uint32_t step) {
    return (unsigned)(((uint64_t)step*32000u+0x80000000ULL)>>32);
}
static inline unsigned s56_weight(unsigned hz, unsigned mode) {
    /* Q8 weighting, smooth within bands. Never delete a measured partial. */
    static const uint16_t freq[]={0,4500,6500,8000,10000,12000,16000};
    static const uint16_t w[S56_MODE_COUNT][7]={
        {290,290,270,220,115,48,18},
        {320,320,240,120,48,16,8},
        {320,320,280,200,90,28,10}
    };
    if(hz>=16000)return w[mode][6];
    unsigned k=0;while(hz>freq[k+1])++k;
    unsigned a=w[mode][k],b=w[mode][k+1];
    return (a*(freq[k+1]-hz)+b*(hz-freq[k]))/(freq[k+1]-freq[k]);
}
static inline void s56_prepare(s56_voice *v, unsigned tone, unsigned mode) {
    uint32_t raw[S56_PARTIALS]={0};unsigned strongest=0;
    for(unsigned k=0;k<S56_PARTIALS;k++){v->step[k]=0;v->level[k]=0;}
    if(tone&112u){
        const s58_note *q=(tone&64u)?&s60_notes[tone&15u]:(tone&48u)==48u?&s59_notes[tone&15u]:&s58_notes[tone&15u];
        for(unsigned k=0;k<5;k++){
            v->step[k]=q->step[k];
            raw[k]=(uint32_t)q->gain[k]*s56_weight(s56_hz(q->step[k]),mode);
            if(q->gain[k]>q->gain[strongest])strongest=k;
        }
    }else{
        const s56_note *q=&s56_notes[tone];
        for(unsigned k=0;k<3;k++){
            v->step[k]=q->step[k];
            raw[k]=(uint32_t)q->gain[k]*s56_weight(s56_hz(q->step[k]),mode);
            if(q->gain[k]>q->gain[strongest])strongest=k;
        }
    }
    if(mode==S56_ENHANCED && s56_hz(v->step[strongest])>=7200u){
        /* The alternate mode only: reinforce the lower octave if not already
         * present. Combine an identical partial instead of doubling oscillators. */
        uint32_t oct=v->step[strongest]/2u;
        unsigned k=0;while(k<5&&v->step[k]!=oct)++k;
        if(k==5){v->step[k]=oct;v->phase[k]=v->phase[strongest]/2u;}
        raw[k]+=raw[strongest]*2u/3u;
    }
    uint32_t sum=0;uint64_t energy=0;
    for(unsigned k=0;k<S56_PARTIALS;k++){sum+=raw[k];energy+=(uint64_t)raw[k]*raw[k];}
    if(!sum)return;
    /* RMS target ~13k at 100%, with 2.2 dBFS worst-case peak headroom.
     * Retain the explicitly quiet C1 event from R60. */
    uint32_t norm=s56_isqrt(energy);if(!norm)return;
    uint32_t rms_scale=(uint32_t)(((uint64_t)(mode==S56_FILTERED?16500u:19000u)<<16)/norm);
    uint32_t peak_scale=(uint32_t)(((uint64_t)S56_PEAK<<16)/sum);
    uint32_t scale=rms_scale<peak_scale?rms_scale:peak_scale;
    for(unsigned k=0;k<S56_PARTIALS;k++)v->level[k]=(uint16_t)(((uint64_t)raw[k]*scale)>>16);
    /* Limit the sum of ultra-high partials independently. A peak-normalized
     * quiet chimney cue must not turn back into a strong 10–16 kHz signal.
     * Reinvest available headroom in its existing lower partials. */
    unsigned high=0,low=0;uint64_t lo_energy=0,hi_energy=0;
    for(unsigned k=0;k<S56_PARTIALS;k++)if(s56_hz(v->step[k])>=10000u)high+=v->level[k];
    const unsigned high_cap=mode==S56_ORIGINAL?6000u:mode==S56_FILTERED?3500u:4500u;
    if(high>high_cap){
        for(unsigned k=0;k<S56_PARTIALS;k++)if(s56_hz(v->step[k])>=10000u)v->level[k]=(uint16_t)((uint32_t)v->level[k]*high_cap/high);
        high=0;
        for(unsigned k=0;k<S56_PARTIALS;k++){
            unsigned a=v->level[k];
            if(s56_hz(v->step[k])>=10000u){high+=a;hi_energy+=(uint64_t)a*a;}
            else{low+=a;lo_energy+=(uint64_t)a*a;}
        }
        uint32_t goal=mode==S56_FILTERED?16500u:19000u;
        if(low&&lo_energy&&hi_energy<(uint64_t)goal*goal){
            uint32_t want=s56_isqrt((uint64_t)goal*goal-hi_energy);
            uint32_t have=s56_isqrt(lo_energy);
            uint32_t g=(uint32_t)(((uint64_t)want<<16)/have);
            uint32_t cap=(uint32_t)(((uint64_t)(S56_PEAK-high)<<16)/low);
            if(g>cap)g=cap;
            if(g>65536u)for(unsigned k=0;k<S56_PARTIALS;k++)if(s56_hz(v->step[k])<10000u)v->level[k]=(uint16_t)(((uint64_t)v->level[k]*g)>>16);
        }
    }
    if(tone==S56_CHIMNEY_PULSE){
        /* C1 is the short movement cue at the first and subsequent chimney
         * frames. Preserve its existing lower partials and quiet character,
         * but reduce the high-frequency load on the LCD154 speaker.
         * Do not affect B1 (confirmation melody) or any other R60 cue. */
        for(unsigned k=0;k<S56_PARTIALS;k++){
            unsigned hz=s56_hz(v->step[k]);
            uint32_t a=v->level[k]/3u;
            if(hz>=10000u)a/=8u;
            else if(hz>=8000u)a=a*3u/4u;
            else if(hz==6126u)a=a*5u/4u;
            v->level[k]=(uint16_t)a;
        }
    }
}
static inline int32_t s56_sin(uint32_t ph) {
    unsigned i=ph>>24, frac=(ph>>16)&255u;
    return ((int32_t)s56_wave[i]*(int32_t)(256u-frac)+(int32_t)s56_wave[(i+1u)&255u]*(int32_t)frac)/256;
}
static inline int32_t s56_voice_sample(s56_voice *v) {
    int32_t mix=0;
    for(unsigned k=0;k<S56_PARTIALS;k++)if(v->level[k]){
        v->phase[k]+=v->step[k];
        mix+=(int32_t)v->level[k]*s56_sin(v->phase[k]);
    }
    return mix/32768;
}
static inline unsigned s56_mode_valid(int mode){return mode>=0&&mode<S56_MODE_COUNT?(unsigned)mode:S56_ORIGINAL;}
static inline unsigned s56_edge_for(unsigned tone){
    return tone==S56_CHIMNEY_PULSE?S56_CHIMNEY_EDGE:S56_EDGE;
}
static inline int16_t s56_sample_profile(s56_osc *s, uint32_t code, int amp, unsigned mode) {
    mode=s56_mode_valid((int)mode);
    if(s56_is_code(code)){
        unsigned tone=code&127u;
        if(tone!=s->tone||mode!=s->mode||!s->env){
            s->old=s->v;s->fade=s->env?S56_XFADE:0;
            /* Preserve the fractional envelope level on a direct cue change. */
            if(s->env && s56_edge_for(tone)!=s56_edge_for(s->tone))
                s->env=(s->env*s56_edge_for(tone)+s56_edge_for(s->tone)/2u)/s56_edge_for(s->tone);
            s56_prepare(&s->v,tone,mode);s->tone=tone;s->mode=mode;
        }
        if(s->env<s56_edge_for(s->tone))++s->env;
    }else if(!code&&s->env){--s->env;}
    else{*s=(s56_osc){0};return 0;}
    if(!s->env){*s=(s56_osc){0};return 0;}
    int32_t mix=s56_voice_sample(&s->v);
    if(s->fade){
        int32_t old=s56_voice_sample(&s->old);
        mix=(old*(int32_t)s->fade+mix*(int32_t)(S56_XFADE-s->fade))/(int32_t)S56_XFADE;
        --s->fade;
    }
    if(amp<0)amp=0;
    if(amp>10000)amp=10000;
    if(s->tone==S56_CHIMNEY_PULSE){
        /* Smoothstep attack/release: zero slope at both ends, no hard edge.
         * Q12 keeps all multiplies safely within int32. */
        uint32_t x=s->env*4096u/S56_CHIMNEY_EDGE;
        uint32_t g=(uint32_t)(((uint64_t)x*x*(12288u-2u*x))>>24);
        mix=mix*(int32_t)g/4096;
    }else mix=mix*(int32_t)s->env/(int32_t)S56_EDGE;
    return (int16_t)(mix*amp/10000);
}
static inline int16_t s56_sample(s56_osc *s,uint32_t code,int amp){return s56_sample_profile(s,code,amp,S56_ORIGINAL);}
#endif
