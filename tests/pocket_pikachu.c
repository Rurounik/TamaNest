// SPDX-License-Identifier: GPL-3.0-or-later
/* Built in a temporary directory by pocket_pikachu.py.
 * Runs the two supplied files through the actual Classic game dispatch. */
#include <assert.h>
#include "classic_game.c"

static uint8_t rom[PK2_ROM_SIZE];
static uint16_t picture[128 * 128];
static unsigned tones, stops;

static void buzzer(uint64_t ns, unsigned hz)
{
    assert(ns == cls_time_ns());
    if (hz) tones++; else stops++;
}

static void start(const char *path, uint32_t size, uint32_t crc, uint8_t kind)
{
    FILE *f = fopen(path, "rb");
    assert(f && fread(rom, 1, size, f) == size && fgetc(f) == EOF);
    assert(!fclose(f));
    assert(cls_known_size(size) && cls_crc32(rom, size) == crc);
    assert(!cls_identify(crc, size - 1) && !cls_identify(crc ^ 1u, size));
    const ClsInfo *ci = cls_identify_file("any name.bin", crc, cls_fnv_add(0x811c9dc5u, rom, size), size, -1);
    assert(ci && ci->kind == kind && ci->motion == CLS_MOT_STEP && cls_pm_pad(kind));
    assert(cls_open(ci, rom) && !cls_is_pmini());
    assert(!cls_time_ns());
    tones = stops = 0;
}

static void run_ms(uint32_t ms, uint8_t buttons)
{
    uint64_t end = cls_time_ns() + (uint64_t)ms * 1000000;
    cls_pm_touch(buttons & 0xf8);
    cls_run_us(ms * 1000u, buttons & 7, buzzer);
    assert(cls_time_ns() == end);
    assert(!s_pk || !s_pk->s.illegal);
    assert(!s_pk2 || pk2_valid(&s_pk2->s));
    cls_picture(picture);
}

static void tap(uint8_t key)
{
    run_ms(8, key);
    run_ms(350, 0);
}

static void touch_test(void)
{
    bool edge = false;
    for (int n = 240; n <= 480; n *= 2) {
        for (int i = 0; i < n/3; i++) {
            assert(cls_pm_point(i, n/2, n, true, &edge) == CLS_PM_LEFT);
            assert(cls_pm_point(n-1-i, n/2, n, true, &edge) == CLS_PM_RIGHT);
            assert(cls_pm_point(n/2, i, n, true, &edge) == CLS_PM_UP);
            assert(cls_pm_point(n/2, n-1-i, n, true, &edge) == CLS_PM_DOWN);
        }
        assert(!cls_pm_point(n/2, n/2, n, true, &edge)); /* crossing the center */
        assert(!cls_pm_point(-1, -1, n, true, &edge));
        assert(cls_pm_point(n/2, n/2, n, true, &edge) == CLS_PM_SELECT);
        assert(!cls_pm_point(n/2, n/2, n, false, &edge)); /* Pokemon mini */
        assert(!cls_pm_point(n, 0, n, true, &edge));
    }
    puts("Both touch layouts, crossing, release and SELECT passed");
}

static uint32_t frame(void) { return cls_crc32(picture, sizeof picture); }
static void paint_test(void)
{
    ClsPocketPaint p;
    for (int c = 0; c <= 0xffff; ++c) {
        uint16_t custom[4] = {0xffff, c, 0, 0};
        cls_set_palette(custom);
        for (int mode = 0; mode < CLS_PK_MODES; ++mode) {
            pk_paint(&p, true, mode, 32, true);
            assert(pk_safe_ink(p.dot[1]) == p.dot[1] && pk_safe_ink(p.grid[1]) == p.grid[1]);
            if (mode == CLS_PK_OFF) assert(p.dot[1] == p.grid[1]);
            if (mode == CLS_PK_VIVID) assert(p.dot[1] != p.grid[1]);
        }
    }
    cls_set_palette(NULL);
    puts("All 65536 RGB565 colours passed the skin key and grid checks");
}
static void check_pixel_colour(uint16_t solid, uint16_t dot, uint16_t grid)
{
    assert(dot != grid);
    for (int i = 0; i < 3; ++i) {
        int shift = i == 0 ? 11 : i == 1 ? 5 : 0, mask = i == 1 ? 63 : 31;
        int d = (dot >> shift) & mask, g = (grid >> shift) & mask;
        /* With the original palette the average rounds to the unfiltered value. */
        assert((4*d + 5*g + 4) / 9 == ((solid >> shift) & mask));
    }
}
static void dots_test(void)
{
    const int width = s_pk2 ? 40 : 36, height = s_pk2 ? 31 : 30;
    const int left = s_pk2 ? 4 : 10, top = s_pk2 ? 29 : 34;
    const uint16_t custom[4] = {0xffff, 0x7f00, 0xf090, 0x1111};
    static uint16_t dotted[128 * 128], vivid[128 * 128], skin[128 * 128];
    const uint32_t initial = frame();
    const uint64_t now = cls_time_ns();
    assert(cls_pocket_mode() == CLS_PK_LCD && cls_snapshot());
    for (int i = 0; i < 128*128; ++i) skin[i] = 0x7bef + (i % 7);
    for (int mode = 0; mode < 4; ++mode) {
        cls_set_palette(mode == 1 ? custom : NULL);
        cls_set_skin(mode == 2 ? skin : NULL, NULL, NULL);
        cls_set_keyed(mode == 3);
        assert(cls_picture(dotted) && !cls_picture(picture));
        cls_set_pocket_mode(CLS_PK_VIVID);
        assert(cls_pocket_mode() == CLS_PK_VIVID && cls_picture(vivid));
        assert(!memcmp(dotted, vivid, top * 128 * sizeof *picture));
        cls_set_pocket_mode(CLS_PK_OFF);
        assert(cls_pocket_mode() == CLS_PK_OFF && cls_picture(picture));
        cls_set_pocket_mode(CLS_PK_OFF);
        assert(!cls_picture(picture));  /* no new frame while idle */
        assert(!memcmp(dotted, picture, top * 128 * sizeof *picture));
        int lit = 0;
        for (int y = 0; y < height; ++y) for (int x = 0; x < width; ++x) {
            const int base = (top + 3*y)*128 + left + 3*x;
            const unsigned v = s_pk2 ? pk2_pixel(&s_pk2->s, x, y + 1) : s_pkpix[y*width+x];
            if (v) {
                ++lit;
                assert(vivid[base] != vivid[base + 2]);
                if (!mode) check_pixel_colour(picture[base], vivid[base], vivid[base + 2]);
            }
            for (int j = 0; j < 3; ++j) for (int i = 0; i < 3; ++i) {
                const int p = base + 128*j + i;
                const uint16_t bg = mode == 3 ? CLS_KEY_BG : mode == 2 ? skin[p] : picture[0];
                if (!v) assert(vivid[p] == dotted[p]);
                else {
                    assert(vivid[p] == vivid[base + (j == 2 || i == 2 ? 2 : 0)]);
                    if (mode == 3) assert(pk_safe_ink(vivid[p]) == vivid[p]);
                }
                if (v) assert(picture[p] == picture[base] && picture[p] != bg);
                else assert(picture[p] == bg);
                if (j == 2 || i == 2) assert(dotted[p] == bg);
                else if (v) assert(dotted[p] == picture[p]);
                else if (mode == 3) assert(dotted[p] == CLS_KEY_GH);
                else if (mode == 2) assert(dotted[p] == mix565(INK, bg, 3, 64));
                else assert(dotted[p] != bg);
            }
        }
        assert(lit && lit < width*height);
        cls_set_pocket_mode(CLS_PK_LCD);
        assert(cls_picture(picture) && !memcmp(dotted, picture, sizeof picture));
    }
    cls_set_keyed(false);
    assert(cls_picture(picture) && frame() == initial && cls_time_ns() == now);
    if (s_pk2) assert(!memcmp(s_pk2snap, &s_pk2->s, sizeof *s_pk2snap));
    else assert(!memcmp(s_pksnap, &s_pk->s, sizeof *s_pksnap));
    printf("%dx%d dots, three pixel modes, colours, counter, skins and unchanged state passed\n", width, height);
}

static void save_test(const char *name)
{
    cls_force_picture();
    assert(cls_picture(picture));
    uint32_t before = frame();
    assert(cls_snapshot() && cls_write_snapshot(name));
    cls_reset();
    assert(cls_load(name));
    assert(cls_picture(picture) && frame() == before);
    FILE *f = fopen(name, "rb");
    FILE *bad = fopen("broken.sav", "wb");
    assert(f && bad);
    int b, pos = 0;
    while ((b = fgetc(f)) != EOF) assert(fputc(b ^ (pos++ == 72), bad) != EOF);
    assert(!fclose(f) && !fclose(bad));
    assert(!cls_load("broken.sav"));
    cls_force_picture();
    assert(cls_picture(picture) && frame() == before);
}

static void mono(const char *path)
{
    start(path, PP_ROM_SIZE, PP_ROM_CRC, CLS_PIKA);
    run_ms(5000, 0);
    assert(cls_screen_on());
    run_ms(70, 1); run_ms(3400, 0);
    run_ms(25, 1); run_ms(1300, 0);
    run_ms(25, 1); run_ms(4800, 0);
    assert(s_pkdig[6]);
    run_ms(12, CLS_PM_RIGHT); run_ms(1100, 0);
    assert(s_pkdig[7]);
    run_ms(12, CLS_PM_RIGHT); run_ms(1100, 0);
    assert(s_pkdig[5]);
    run_ms(12, CLS_PM_LEFT); run_ms(1100, 0);
    assert(s_pkdig[7] && tones && stops);
    for (unsigned i = 0; i < 5; ++i) { cls_dt_step(); run_ms(510, 0); }
    run_ms(1500, 0);
    assert(s_pkdig[4] == 0x6d);
    dots_test();
    save_test("mono.sav");
    assert(cls_crc32(rom, PP_ROM_SIZE) == PP_ROM_CRC);
    cls_close();
    puts("1998 boot, setup, icon changes, five steps, buzzer and save passed");
}

static unsigned decimal(unsigned v)
{
    assert((v >> 4) < 10 && (v & 15) < 10);
    return (v >> 4) * 10 + (v & 15);
}
static unsigned rtc(void)
{
    const uint8_t *r = s_pk2->s.ram;
    return decimal(r[0x43])*3600 + decimal(r[0x44])*60 + decimal(r[0x45]);
}
static unsigned handler(void)
{
    return s_pk2->s.ram[0x76] | (s_pk2->s.ram[0x77] << 8);
}
/* Probe the lit bars of the rendered units digit, not just the step RAM.
 * The toy draws a seven with the upper left bar illuminated too. */
static unsigned units_digit(void)
{
    static const unsigned x[] = {4, 8, 8, 4, 0, 0, 4}, y[] = {0, 4, 14, 18, 14, 4, 9};
    unsigned d = 0;
    for (int k = 0; k < 7; k++)
        if (picture[(5+y[k])*128 + 112+x[k]] == cls_ink()) d |= 1u << k;
    return d;
}
static void color(const char *path)
{
    start(path, PK2_ROM_SIZE, PK2_ROM_CRC, CLS_PIKA2);
    assert(!cls_load("mono.sav"));
    run_ms(950, 0);
    assert(cls_screen_on() && s_pk2->s.contrast == 32);
    assert(cls_snapshot());
    const pk2_state boot = *s_pk2snap;
    for (int i = 0; i < 63; ++i) {
        s_pk2->s = boot;
        cls_rebase();
        run_ms(i, 0);
        run_ms(8, CLS_PM_RIGHT);
        run_ms(150, 0);
        assert(s_pk2->s.ram[0x11] == 0x81);
    }
    run_ms(500, CLS_PM_RIGHT);
    run_ms(240, 0);
    assert(s_pk2->s.ram[0x11] > 0x82);
    cls_reset();
    run_ms(950, 0);
    tap(1); tap(CLS_PM_UP); tap(1); tap(1); tap(1);
    run_ms(8200, 0);
    uint8_t *r = s_pk2->s.ram;
    assert(r[0x279] == 2 && r[0x43] == 1 && handler() == 0x24d6);
    assert(r[0x27a] == 1 && tones && stops);
    assert(!cls_picture(picture));
    dots_test();
    const uint16_t custom[4] = {0xffff, 0x7f00, 0xf090, 0x1111};
    uint32_t normal = frame();
    cls_set_palette(custom);
    assert(cls_picture(picture) && frame() != normal);
    cls_set_palette(NULL);
    assert(cls_picture(picture) && frame() == normal);
    tap(CLS_PM_RIGHT); assert(r[0x27a] == 2);
    tap(CLS_PM_LEFT); assert(r[0x27a] == 1);
    tap(4); assert(handler() == 0x25af && r[0x27e] == 0);
    tap(CLS_PM_DOWN); assert(r[0x27e] == 1);
    tap(CLS_PM_UP); assert(r[0x27e] == 0);
    tap(2); tap(CLS_PM_SELECT); assert(handler() == 0x32f0);
    tap(2);
    assert(handler() == 0x24d6);
    puts("Color setup, 63 tap offsets, hold, all directions, START, SELECT and palette passed");
    static const uint8_t digits[] = {0x3f,0x06,0x5b,0x4f,0x66,0x6d,0x7d,0x27,0x7f,0x6f};
    for (int i = 0; i < 100; ++i) {
        if (i < 10) assert(units_digit() == digits[i]);
        cls_dt_step();
        run_ms(270, 0);
    }
    run_ms(2500, 0);
    assert(r[0x27] == 1 && !r[0x28] && r[0x3f] == 5);
    tap(CLS_PM_RIGHT); tap(CLS_PM_RIGHT); tap(1);
    run_ms(1200, 0);
    assert(handler() == 0x3d10);
    tap(1); run_ms(2400, 0);
    assert(!r[0x3f]);
    tap(CLS_PM_UP); tap(1); run_ms(5000, 0);
    tap(2); run_ms(1000, 0);
    if (handler() == 0x3d10) { /* first B collects the bonus on a win */
        assert(r[0x3f] > 0);
        tap(2); run_ms(1000, 0);
    }
    assert(handler() == 0x24d6);
    puts("All ten digits, 100 steps, five Watts, card game and return to home passed");
    run_ms(63000, 0);
    assert(!cls_screen_on());
    tap(2);
    assert(!s_pk2->keys && !cls_screen_on());
    cls_dt_step(); cls_dt_step();
    run_ms(10, 0);
    save_test("color.sav");
    assert(!cls_screen_on());
    run_ms(1500, 0);
    assert(r[0x28] == 2 && !s_pk2->s.steps_due);
    tap(1); run_ms(850, 0);
    assert(cls_screen_on());
    save_test("color.sav");
    const unsigned initial = rtc();
    for (unsigned i = 1; i <= 1440; i++) {
        if (i % 30 == 0) { run_ms(40, 1); run_ms(59960, 0); }
        else run_ms(60000, 0);
        assert(rtc() == (initial + i*60) % 86400);
        assert(cls_snapshot());
    }
    assert(cls_crc32(rom, PK2_ROM_SIZE) == PK2_ROM_CRC);
    cls_close();
    puts("Color standby, pending steps, save, bad CRC, wake and 1440 RTC checks passed");
}

int main(int argc, char **argv)
{
    assert(argc == 3);
    paint_test();
    touch_test();
    mono(argv[1]);
    color(argv[2]);
    start(argv[1], PP_ROM_SIZE, PP_ROM_CRC, CLS_PIKA);
    assert(!cls_load("color.sav") && cls_load("mono.sav"));
    cls_close();
    puts("Cross-model save rejection and return to 1998 passed");
    return 0;
}
