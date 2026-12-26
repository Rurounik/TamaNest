// SPDX-License-Identifier: GPL-3.0-or-later
/* Native regression test, no ESP-IDF or hardware required.
 * cc -std=c17 -O2 -Imain tests/tamagezi.c main/tamagezi.c -o tgz_test
 * ./tgz_test <path-to-owned-English-cartridge.bin>
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "tamagezi.h"
#include "nest_minute.h"

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr,"Failed line %d: %s\n",__LINE__,#expr); exit(1); } } while (0)

static uint8_t rom[TGZ_ROM_BYTES];
static Tgz game, reference;
static unsigned audible, windows;
static void audio(int16_t sample) { if (sample) audible++; }
static void display(const uint16_t *pixels) { (void)pixels; windows++; }

static void advance(Tgz *m, int64_t us, int max_step, unsigned keys)
{
    while (us>0) {
        int n = us>max_step ? max_step : (int)us;
        tgz_run(m,n*(TGZ_HZ/1000000),keys);
        CHECK(!m->fault);
        us -= n;
    }
    CHECK(tgz_state_valid(&m->s));
}

static void tap(unsigned k,int down_ms,int up_ms)
{
    advance(&game,down_ms*1000,2500,k);
    advance(&game,up_ms*1000,2500,0);
}

static void start(const char *file)
{
    const uint8_t *pages[64];
    FILE *f = fopen(file,"rb");
    CHECK(f);
    CHECK(fread(rom,1,sizeof rom,f)==sizeof rom && fgetc(f)==EOF && !ferror(f));
    CHECK(!fclose(f));
    uint32_t crc = ~0u;
    for (unsigned i=0;i<sizeof rom;i++) {
        crc ^= rom[i];
        for (int k=0;k<8;k++) crc = (crc>>1) ^ ((0u-(crc&1u)) & 0xedb88320u);
    }
    CHECK(~crc==TGZ_ROM_CRC);
    for (unsigned i=0;i<64;i++) pages[i] = rom + i*65536;
    tgz_reset(&game,pages);
    game.fast_video=true;
    game.stream_audio=true;
    game.present = display;
    game.sample = audio;
    /* New pet, date, clock, egg, one letter and Confirm. */
    tap(0,0,550);
    tap(2,140,480); tap(1,140,480); tap(2,140,750);
    tap(1,140,480); tap(2,140,1100);
    for (int i=0;i<7;i++) tap(2,140,480);
    tap(0,0,21500);
    tap(2,140,480);
    for (int i=0;i<10;i++) tap(1,180,540);
    tap(2,140,1300);
    CHECK(!(game.s.ram[0x9f]&32) && game.s.lit && windows && audible);
    CHECK(!tgz_sleep_us(&game));
    for (int i=0;i<150 && !tgz_sleep_us(&game);i++) advance(&game,1000000,2500,0);
    CHECK(tgz_sleep_us(&game)>0 && !game.s.lit);
}

/* A status/food page consists of independent LCD windows. Check all
 * final composites, including the last one before a static screen. */
static void lists(const TgzState *first)
{
    static const char *const path[]={"aab","aaba","aaaabaaab"};
    static uint16_t pet[4096], other[4096], prev[TGZ_W*TGZ_H];
    uint8_t w,h;
    game.s=*first;
    CHECK(tgz_pet(&game,pet,0xf81f,&w,&h));
    CHECK(w>10 && h>10 && w<=64 && h<=64);
    unsigned transparent=0;
    for (int i=0;i<w*h;i++) transparent+=pet[i]==0xf81f;
    CHECK(transparent && transparent<w*h/2);
    unsigned groups=0;
    for (int i=0;i<256;i++) {
        game.s.ram[0x49f]=i;
        if (!tgz_has_pet(&game)) continue;
        uint8_t a,b;
        CHECK(tgz_pet(&game,other,0xf81f,&a,&b));
        CHECK(a>8 && b>8 && a<=64 && b<=64);
        groups++;
    }
    CHECK(groups==28);
    for (int j=0;j<3;j++) {
        game.s=*first;
        game.release_cycles=0;
        tap(1,140,350);
        for (const char *p=path[j];*p;p++) tap(*p=='a'?1:2,130,420);
        tap(0,0,600);
        for (int item=0;item<5;item++) {
            unsigned n=windows;
            if (j==2 && !item) {
                /* Wait for the supermarket greeting to expire on its own.
                 * Both render paths must use the same guest duration. */
                for (int k=0;k<200 && game.s.ram[0x47e]!=0x95;k++) tap(0,0,100);
                tap(0,0,600);
            } else tap(item?1:2,130,1120);
            CHECK(windows-n>=(j==2?5u:4u));
            CHECK(game.s.lit && !game.s.wait && game.s.ram[0x47e]==0x95);
            const uint16_t *p=game.s.fb;
            CHECK(memcmp(prev,p,sizeof prev));
            memcpy(prev,p,sizeof prev);
            int graphic=0,text=0;
            for (int y=34;y<=83;y++) for (int x=10;x<148;x++) {
                if (p[y*TGZ_W+x]==p[y*TGZ_W+6]) continue;
                if (j==2 ? x<87 : y<70) graphic++; else text++;
            }
            CHECK(graphic>35 && text>12);
            uint8_t a,b;
            CHECK(tgz_pet(&game,other,0xf81f,&a,&b));
            CHECK(w==a && h==b && !memcmp(other,pet,w*h*2));
        }
    }
    game.s=*first;
    game.release_cycles=0;
    puts("28 pet groups and 15 food, snack and shop pages passed.");
}

#include "tamagezi_av.inc"
#include "tamagezi_r20.inc"
#include "tamagezi_rtc.inc"
#include "tamagezi_label_checks.inc"
#ifdef TGZ_TEST_LINK
#include "tamagezi_link.inc"
#endif

int main(int argc,char **argv)
{
    if (argc!=2) { fputs("Pass the English Tamagezi ROM path.\n",stderr); return 2; }
    start(argv[1]);
    const Tgz sleeping=game;
    label_checks(&sleeping);
    game=sleeping;
#ifdef TGZ_TEST_LINK
    link_checks(&sleeping);
    game=sleeping;
#endif
    care_checks(&sleeping);
    r20_checks(&sleeping);
    timing_checks(&sleeping);
    TgzState first = game.s;
    lists(&first);
    const int offsets[] = {0,10000,7770000,17500000};
    for (int k=1;k<=4;k*=2) for (int j=0;j<4;j++) {
        game.s = first;
        advance(&game,offsets[j],1000000,0);
        tap(k,115,250);
        CHECK(!game.s.wait && game.s.lit);
    }
    puts("Boot, pet, screen, audio, standby and 12 manual wake checks passed.");
    game.s = first;
    reference = game;
    reference.fast_video=false;
    reference.sample = NULL;
    reference.present = NULL;
    const int64_t day = INT64_C(86400000000);
    int64_t elapsed = 0, longest = 0;
    unsigned naps = 0, checks = 0, minute_changes = 0;
    unsigned dark_windows=windows;
    while (elapsed<day) {
        int64_t left = tgz_sleep_us(&game);
        NestNapPlan plan = nest_plan(elapsed,elapsed+left,1);
        int64_t step = left>0 ? left+20000 : 100000;
        if (plan.wake_us) {
            step = plan.wake_us-elapsed;
            CHECK(step>0 && step<left);
            naps++;
            if (step>longest) longest = step;
        }
        if (step>day-elapsed) step = day-elapsed;
        uint8_t minute = game.s.rtc[1];
        advance(&reference,step,15625,0);
        advance(&game,step,1000000,0);
        CHECK(!memcmp(&game.s,&reference.s,sizeof game.s));
        if (game.s.rtc[1]!=minute) minute_changes++;
        elapsed += step;
        checks++;
    }
    CHECK(!memcmp(first.rtc,game.s.rtc,3) && minute_changes==1440);
    CHECK(naps>=1440 && longest>59000000 && longest<=NEST_NAP_US);
    CHECK(memcmp(first.eeprom,game.s.eeprom,sizeof first.eeprom));
    CHECK(windows==dark_windows && !game.s.lit && game.s.wait);
    tap(1,100,380);
    CHECK(game.s.lit && !game.s.wait && windows>dark_windows);
    const uint8_t *r=game.s.ram;
    CHECK(r[0x5f7]==first.ram[0x5f7]+24 && r[0x49a]+24==first.ram[0x49a]);
    CHECK(r[0x456]==first.ram[0x456]+1 && r[0x44a]==first.ram[0x44a]+1);
    CHECK(r[0x4f8]==first.ram[0x4f8] && r[0x4f7]==first.ram[0x4f7]);
    puts("24 hour events, one age day, one calendar day, zero automatic LCD activations.");
    printf("24 hours, %u state comparisons, %u minute changes, %u nap windows, longest %lld us.\n",
           checks,minute_changes,naps,(long long)longest);
    return 0;
}
