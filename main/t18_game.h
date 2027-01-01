#pragma once
/* Tamagotchi Meets / On (TG18 firmware) games in TamaNest: the T18 core (components/t18_core, from Paramix Studio's
 * T18Emu) with TamaNest's ROM store, saves, screen and sound. main.c does the menus, display and audio. */
#include <stdint.h>
#include <stdbool.h>

#define T18G_W 128
#define T18G_H 128
#define T18G_HZ 96000000u                 /* the core's time base (master ticks per second) */

/* true when the file at path is a TG18 ROM image ("SPII" at the start, 8 MB) */
bool t18g_is_rom(const char *path);

/* start: blk = the ROM's 64 KB blocks (ROM store / memory; NULL = all 0xFF). state_mem: at least t18g_state_bytes()
 * of fast internal RAM to use for the core's state (or NULL: PSRAM). Fresh power-on. */
uint32_t t18g_state_bytes(void);
bool t18g_open(const uint8_t *const blk[128], void *state_mem);
void t18g_close(void);
void t18g_reset(void);                    /* RESTART ROM: the toy's reset, its flash (save) is kept */

/* Picture cost, in sixteenths. Native timing stays at 16. */
#define T18G_MENU_Q 1u
#define T18G_ROOM_Q 8u
/* True only for the verified ON Wonder Garden cartridge. */
bool t18g_wonder(void);
bool t18g_seamless(void);
bool t18g_take_clock_frame(void);      /* emulator task only */
bool t18g_item_selector(void);         /* emulator task only */
bool t18g_off(void);
int64_t t18g_alarm_us(void);
void t18g_radio_busy(bool busy);
void t18g_fast_menus(bool enabled);
bool t18g_wg_presented(void);
void t18g_wg_input(bool playing,int before,int mask);
/* run: us of guest time with the buttons in mask (A 1, B 2, C 4) */
void t18g_run_us(uint32_t us, int mask);
uint64_t t18g_cycles(void);               /* master ticks so far */
uint64_t t18g_idle_ticks(void);           /* master ticks the game's CPU spent waiting (halted / idle loops skipped) */
uint32_t t18g_tone_hz(void);              /* buzzer frequency now, 0 = silent */
bool t18g_screen_on(void);                /* the game's screen is lit (off = the pet sleeps / power saving) */
/* the latest finished picture (RGB565, 128x128) into dst; true if there was a new one since the last call */
bool t18g_take_picture(uint16_t *dst);
/* Emulator task only. Consume one finished picture. The view expires at
 * the next game operation. repeat is true only for a known heartbeat. */
const uint16_t *t18g_take_view(bool *repeat);
/* Under the ready lock, immediately after take_view on a seamless
 * refresh. Both buffers must be full-sized, heap-owned RGB565 frames.
 * The caller owns the returned frame, read-only until the next swap. */
uint16_t *t18g_exchange_view(uint16_t *spare);

/* the game's CPU at 4/k of its clock (k 4 = full speed .. 16 = a quarter); timers, clock and sound stay on time.
 * Busy scenes poll a lot between pictures: a slower CPU mostly shortens that polling (Paramix's CPU_ADAPT). */
void t18g_set_cpu_k(int k);

/* which LCD refreshes become pictures (TamaNest's DISPLAY setting). Never one in the middle of a full-screen redraw (the
 * real On shows no half-drawn pictures). 0 AUTHENTIC: every other refresh, up to 60 a second like the real panel;
 * 1 BALANCED: the same at up to 30 a second; 2 SMOOTH: finished pictures when the game waits for its next frame (other
 * drawing after 120 ms without one) */
void t18g_set_draw_mode(int mode);
void t18g_set_native_rate(unsigned hz);

/* the pet's data (the game's Param block; Paramix Studio's offsets: +0x05 hunger 0..6, +0x11 mood 0..30 (100 as an
 * adult), +0x20 Tamapoints (16 bit), +0x52 stage (0 egg .. 4 adult), +0x16 flags (bit 0 sick, bit 7 toothache,
 * bit 4 gone), +0x0C calls). -1 / nothing while not found. Emulator task (or between run calls) for writes. */
uint32_t t18g_param_addr(void);
uint32_t t18g_age_sec_off(void);         /* EZGROW: Param offset of the age's seconds counter, 0 = unknown */
int t18g_param_rd(uint32_t off, int n);
void t18g_param_wr(uint32_t off, uint32_t v, int n);

/* snapshots: the game's whole RAM (128 KB; emulator task) */
#define T18G_RAM_BYTES 0x20000u
void t18g_ram_copy(uint8_t *dst);
int t18g_ram_rd(uint32_t addr);
uint32_t t18g_loc_switch(void);           /* pet data offset of the downloaded-location switches (slot 0, slot 1 = +1), 0 = unknown */
bool t18g_home_shortcut(bool armed);    /* FAST MENUS: skip the half-second wait back to the home screen (after each step) */
uint32_t t18g_home_byte(void);            /* address of the "home room on screen" byte, 0 = not found */
int t18g_away(void);                      /* 1 = the pet is out (outing / hotel), 0 = no, -1 = unknown for this ROM */           /* one byte of the game's RAM (0xF8000000..), -1 outside */

/* DLC: the game's flash, read and overwritten directly (emulator task only); t18_flash_rd is in t18soc.h */
bool t18g_flash_prepare(uint32_t a,uint32_t n,uint32_t param);
/* Read-only. Use inside the emulation job, never retain across writes or a task switch. */
const uint8_t *t18g_flash_view(uint32_t a,uint32_t n);
bool t18g_flash_matches(uint32_t a,const uint8_t *d,uint32_t n);
void t18g_flash_put(uint32_t a, const uint8_t *d, uint32_t n);
void t18g_flash_fill(uint32_t a, uint8_t v, uint32_t n);

/* clock */
void t18g_set_time(int y, int mo, int d, int h, int mi, int s);
bool t18g_clock_was_set(void);            /* the game set its own clock since the last call (e.g. a first start) */

/* saves: snapshot (between run calls), then write it; load before running */
bool t18g_checkpoint(void);
void t18g_checkpoint_end(bool keep);
bool t18g_snapshot(void);                 /* into memory (PSRAM) */
bool t18g_write_snapshot(const char *path);
bool t18g_load(const char *path);         /* false: no save / not for this ROM: keep the fresh start */
bool t18g_load_nomem(void);               /* (2026-12-18) the last t18g_load failed for want of PSRAM (not a bad save) */
int t18g_save_blocks(const char *path);     /* 64 KB flash blocks a save changes, -1 = none */
uint32_t t18g_cow_fails(void);            /* (2026-12-18) flash writes lost since the game opened (no PSRAM): never save then */
int t18g_sleep_state(void);               /* (2026-12-18) the game's own answer: 0 awake, 1 just woke, 2 sleepy, 3 asleep, -1 unknown (emulator task) */
bool t18g_flash_written(void);            /* the game wrote its own flash since the last call */
uint32_t t18g_flash_blocks(void);         /* 64 KB blocks the game has written so far */

/* the toy's Bluetooth (t18_ble.c; emulator task only) */
void t18g_ble_connect(int on);                          /* a phone connected / gone */
int t18g_ble_from_phone(const uint8_t *d, int n);       /* 1 taken, 0 no room yet (try again later) */
int t18g_ir_menu(void); /* native connection dispatcher: 1 active, 0 inactive, -1 unknown ROM */
char t18g_ir_activity(void);
int t18g_ir_rx_enabled(void); /* guest UART receiver enabled */
int t18g_ble_discoverable(void);                        /* the game wants to be found (its app mode) */

/* the pet's character name from the ROM's own table (English On / English-patched Meets; false otherwise) */
bool t18g_char_name(char *out, int n);
void t18g_char_name_reset(void);
