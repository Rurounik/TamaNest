// SPDX-License-Identifier: GPL-3.0-or-later
/* 32 kHz mono. Leave room for a 150 ms cold codec start. Publish a batch
 * per guest slice, rather than doing two cross-core loads per sample. */
enum { TGZ_PCM_SIZE=8192, TGZ_LEAD=9*AUDIO_CHUNK, TGZ_MUSIC_LEAD=14*AUDIO_CHUNK, TGZ_RAMP=32 };
// The ring fills during codec wake. The open-device threshold is tested
// against that same queue, after wake, never added to the startup delay.
// Keep room for a late 80 ms guest slice plus two DMA periods at startup.
_Static_assert(TGZ_PCM_SIZE>32*(AUDIO_WAKE_MS+80)+3*AUDIO_CHUNK,"PCM cold start");
_Static_assert(TGZ_PCM_SIZE>TGZ_MUSIC_LEAD+32*80+AUDIO_CHUNK,"PCM warm catch-up");
_Static_assert((TGZ_PCM_SIZE&(TGZ_PCM_SIZE-1))==0,"Tamagezi PCM ring");
static EXT_RAM_BSS_ATTR int16_t tgz_pcm[TGZ_PCM_SIZE];
static unsigned tgz_head,tgz_tail,tgz_active,tgz_dark,tgz_streaming,tgz_generation;
// A suspended Digivice parks the PCM producer until the UI signals resume.
enum { PCM_PARKED=2 };
static unsigned tgz_underruns,tgz_drops,tgz_music_buffer;
static struct {
    unsigned w,free_slots;
} tgz_writer;

static void tgz_audio_begin(void)
{
    unsigned r=__atomic_load_n(&tgz_tail,__ATOMIC_ACQUIRE);
    tgz_writer.free_slots=TGZ_PCM_SIZE-(tgz_writer.w-r);
}
static void tgz_sample(int16_t sample)
{
    if (!tgz_writer.free_slots) {
        if (s_spk_dev && s_sound) __atomic_fetch_add(&tgz_drops,1,__ATOMIC_RELAXED);
        return;
    }
    tgz_pcm[tgz_writer.w++ & (TGZ_PCM_SIZE-1)]=sample;
    tgz_writer.free_slots--;
}
static void tgz_audio_end(bool playing)
{
    if (playing) __atomic_store_n(&tgz_streaming,1,__ATOMIC_RELEASE);
    __atomic_store_n(&tgz_head,tgz_writer.w,__ATOMIC_RELEASE);
    if (!playing) __atomic_store_n(&tgz_streaming,0,__ATOMIC_RELEASE);
}

/* These are sampled voices, not tone periods. Keep the actual cartridge
 * waveform. A DC blocker and two one-pole filters shape the PCM at 32 kHz.
 * Keep level and filter history across codec writes, never across menus. */
typedef struct {
    int dc,low,body,tap;
    int16_t last;
    bool primed,recover;
} TgzFilter;
static int16_t tgz_voice(TgzFilter *f,int x,unsigned mode)
{
    if (mode==CL_AUDIO_ORIGINAL) return (int16_t)x;
    f->dc+=(x*256-f->dc)/64;
    x-=f->dc/256;
    f->low+=(x-f->low)/2;
    f->body+=(x-f->body)/5;
    int v;
    if (mode==CL_AUDIO_FILTERED) v=f->low;
    else if (mode==AU_PIEZO) v=(f->low-f->body)*4+(x-f->low);
    else {
        int bright=x*2+(x-f->body)*3/4;
        /* Suppress residual imaging at the top of the 32 kHz band
         * without applying the Filtered profile's treble cut. */
        v=(bright+f->tap)/2;
        f->tap=bright;
    }
    /* Soft knee above 75% of full scale. */
    int a=v<0?-v:v;
    if (a>24576) {
        if (a>240000) a=240000;
        a-=24576;
        a=24576+8191*a/(8192+a);
    }
    return (int16_t)(v<0?-a:a);
}

static void tgz_play(int16_t *out)
{
    static TgzFilter filter;
    static unsigned generation;
    unsigned current=__atomic_load_n(&tgz_generation,__ATOMIC_ACQUIRE);
    if (current!=generation) {
        generation=current;
        filter=(TgzFilter){0};
    }
    unsigned r=__atomic_load_n(&tgz_tail,__ATOMIC_RELAXED);
    unsigned w=__atomic_load_n(&tgz_head,__ATOMIC_ACQUIRE);
    unsigned dark=__atomic_load_n(&tgz_dark,__ATOMIC_ACQUIRE);
    if (!s_spk_dev || !out || s_vlcd_direct || !s_sound || (r==w && dark)) {
        filter=(TgzFilter){0};
        __atomic_store_n(&tgz_tail,w,__ATOMIC_RELEASE);
        if (!s_vlcd_direct && s_audio_open) audio_power(false);
        ulTaskNotifyTake(pdTRUE,dark==PCM_PARKED?portMAX_DELAY:pdMS_TO_TICKS(20));
        return;
    }
    if (!s_audio_open) {
        audio_power(true);
        vTaskDelay(pdMS_TO_TICKS(AUDIO_WAKE_MS));
        return;
    }
    /* Nine writes cover 72 ms of producer jitter. The codec can request
     * multiple writes together, so count samples, not task wakeups.
     * If the producer fell behind, keep the partial block queued and
     * smoothly release / restart instead of splicing PCM onto zero. */
    bool active=__atomic_load_n(&tgz_streaming,__ATOMIC_ACQUIRE);
    if (!active) {
        /* Pair with end-of-burst publication. If another burst began
         * during the read, keep the normal prefill requirement. */
        w=__atomic_load_n(&tgz_head,__ATOMIC_ACQUIRE);
        active=__atomic_load_n(&tgz_streaming,__ATOMIC_ACQUIRE);
    }
    unsigned n=w-r;
    // A Digivice burst may start with speech or effects before its DAC
    // becomes active. Set the reserve once. Short finished cues drain
    // immediately and a primed stream never pauses to change its target.
    if (!filter.primed && n) {
        unsigned lead=__atomic_load_n(&tgz_music_buffer,__ATOMIC_ACQUIRE)?TGZ_MUSIC_LEAD:TGZ_LEAD;
        if (n>=lead || !active || dark)filter.primed=true;
    }
    if (!filter.primed) {
        memset(out,0,AUDIO_CHUNK*sizeof *out);
    } else if (n<AUDIO_CHUNK && active && !dark) {
        __atomic_fetch_add(&tgz_underruns,1,__ATOMIC_RELAXED);
        for (int i=0;i<TGZ_RAMP;i++) out[i]=filter.last*(TGZ_RAMP-1-i)/TGZ_RAMP;
        memset(out+TGZ_RAMP,0,(AUDIO_CHUNK-TGZ_RAMP)*sizeof *out);
        filter=(TgzFilter){.recover=true};
    } else {
        if (n>AUDIO_CHUNK) n=AUDIO_CHUNK;
        int volume=s_sound;
        unsigned mode=s_audio_mode;
        for (unsigned i=0;i<n;i++) {
            int x=tgz_voice(&filter,tgz_pcm[r++ & (TGZ_PCM_SIZE-1)],mode);
            if (filter.recover && i<TGZ_RAMP) x=x*(int)(i+1)/TGZ_RAMP;
            out[i]=(int16_t)(x*volume/100);
        }
        filter.recover=false;
        if (n<AUDIO_CHUNK) memset(out+n,0,(AUDIO_CHUNK-n)*sizeof *out);
        if (!active && r==w) filter=(TgzFilter){0};
        else filter.last=out[AUDIO_CHUNK-1];
    }
    __atomic_store_n(&tgz_tail,r,__ATOMIC_RELEASE);
    esp_codec_dev_write(s_spk_dev,out,AUDIO_CHUNK*sizeof(*out));
}
