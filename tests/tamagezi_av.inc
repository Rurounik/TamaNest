// SPDX-License-Identifier: GPL-3.0-or-later
/* Included only by the native regression runner. Exercise the actual
 * producer, queue, profiles and consumer with a paced codec stand-in. */
#define EXT_RAM_BSS_ATTR
#define AUDIO_CHUNK 256
#define AUDIO_WAKE_MS 150
#define GAME_SPEED_MAX 64
#define pdTRUE 1
#define portMAX_DELAY (-1)
#define pdMS_TO_TICKS(t) (t)
enum { CL_AUDIO_ORIGINAL, CL_AUDIO_FILTERED, CL_AUDIO_ENHANCED, AU_PIEZO };
static int s_sound=100,s_audio_mode;
static bool s_spk_dev=true,s_audio_open=true,s_vlcd_direct;
static void audio_power(bool on) { s_audio_open=on; }
static void vTaskDelay(int n) { (void)n; }
static void ulTaskNotifyTake(int a,int b) { (void)a; (void)b; }
static void esp_codec_dev_write(bool dev,const int16_t *pcm,int size)
{
    CHECK(dev && pcm && size==AUDIO_CHUNK*2);
}
#include "tamagezi_audio.inc"

static int16_t expected[40],rendered[32768];
static unsigned samples;
static void capture(int16_t x)
{
    CHECK(samples<sizeof expected/sizeof *expected);
    expected[samples++]=x;
}

/* Hold the codec clock fixed while delaying the ROM worker by up to
 * 60 ms. Compare both video modes against the same no-stall run. Also
 * check for complete blocks of inserted silence, even if no queued
 * sample was actually lost. Start near the 32-bit queue rollover. */
static void audio_checks(const Tgz *home)
{
    int16_t pcm[AUDIO_CHUNK];
    unsigned length=0;
    tgz_active=1;
    for (int mode=0;mode<4;mode++) for (int pass=0;pass<4;pass++) {
        game=*home;
        game.fast_video=pass&1;
        game.linear_audio=mode!=CL_AUDIO_ORIGINAL;
        game.present=NULL;
        game.sample=tgz_sample;
        s_audio_mode=mode;
        tgz_generation++;
        memset(&tgz_writer,0,sizeof tgz_writer);
        tgz_writer.w=tgz_head=tgz_tail=UINT32_MAX-2048u;
        tgz_streaming=0;
        int t=0;
        unsigned used=0;
        bool playing=false;
        for (int wall=1;wall<=2400;wall++) {
            if (!pass || wall%109>=60 || wall>2100) while (t<wall) {
                unsigned key=t<1600 && t%520<130 ? 1 : 0;
                tgz_audio_begin();
                tgz_run(&game,8000,key);
                tgz_audio_end((game.s.ram[0x28]&6) || game.release_cycles);
                CHECK(!game.fault);
                t++;
            }
            if (wall%8 || (pass==3 && wall<152)) continue;
            unsigned r=tgz_tail;
            tgz_play(pcm);
            unsigned n=tgz_tail-r;
            CHECK(n<=AUDIO_CHUNK && used+n<=sizeof rendered/sizeof *rendered);
            if (playing && tgz_streaming) CHECK(n==AUDIO_CHUNK);
            if (n) playing=true;
            if (!tgz_streaming && tgz_tail==tgz_head) playing=false;
            if (!pass) memcpy(rendered+used,pcm,2*n);
            else CHECK(used+n<=length && !memcmp(rendered+used,pcm,2*n));
            used+=n;
        }
        CHECK(used>8000 && tgz_head==tgz_tail && !tgz_drops && !tgz_underruns);
        if (!pass) length=used;
        else CHECK(used==length);
    }
    tgz_active=0;
    puts("4 profiles, both video modes, 60 ms stalls, cold start and PCM wrap passed.");
}

static void timing_checks(const Tgz *sleeping)
{
    game=*sleeping;
    game.present=NULL;
    game.sample=NULL;
    game.fast_video=false;
    tap(1,140,350);
    CHECK(game.s.lit);
    Tgz home=game;
    /* Same inputs, including the supermarket walk. Compare at every
     * millisecond, not just at the end of an animation or a minute. */
    unsigned checks=0,pcm_count=0;
    for (int scene=0;scene<2;scene++) {
        game=reference=home;
        game.fast_video=true;
        reference.fast_video=false;
        game.linear_audio=reference.linear_audio=scene!=0;
        game.sample=capture;
        unsigned offset=0;
        const char *path=scene?"aaaabaaab":"aabb";
        int end=scene?18000:6500;
        for (int t=0;t<end;t++) {
            int i=t/550;
            unsigned k=i<(int)strlen(path) && t%550<130 ? (path[i]=='a'?1:2) : 0;
            samples=0;
            tgz_run(&game,8000,k);
            unsigned n=samples;
            CHECK(n<=40);
            int16_t batch[40];
            memcpy(batch,expected,2*n);
            samples=0;
            reference.sample=capture;
            tgz_run(&reference,8000,k);
            CHECK(!game.fault && !reference.fault && game.frames==reference.frames);
            CHECK(!memcmp(&game.s,&reference.s,sizeof game.s));
            CHECK(game.release_cycles==reference.release_cycles);
            CHECK(n==samples && !memcmp(batch,expected,2*n));
            offset+=n;
            checks++;
        }
        CHECK(offset>8000);
        pcm_count+=offset;
    }
    printf("Fast Video on/off matched at %u ms boundaries and %u samples.\n",checks,pcm_count);
    audio_checks(&home);
    game=*sleeping;
}
