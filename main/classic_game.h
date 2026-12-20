/* Retired API: declarations only for inert shared UI; no Classic engine. */
#pragma once
#include <stddef.h>
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-parameter"

#pragma once
#include <stdint.h>
#include <stdbool.h>

enum { CLS_TAMA = 0, CLS_TAMA_ALT = 1, CLS_DIGI = 2,
       CLS_YAS = 3,

       CLS_MINI = 4,
       CLS_DTECT = 5,

       CLS_V3 = 6,

       CLS_T7 = 7,

       CLS_DPOW = 8,

       CLS_PMINI = 9,

       CLS_URA = 10,

       CLS_DEVIL = 11 };


enum { CLS_CLK_NONE = 0, CLS_CLK_24, CLS_CLK_12, CLS_CLK_UMI, CLS_CLK_OTCH, CLS_CLK_MINI, CLS_CLK_V3, CLS_CLK_T7,
       CLS_CLK_SANTA,
       CLS_CLK_URA,
       CLS_CLK_DEVIL };

enum { CLS_MOT_NONE = 0, CLS_MOT_OTCH, CLS_MOT_DTECT, CLS_MOT_CASE, CLS_MOT_DPOW };

typedef struct {
    const char *name;
    const char *year;
    uint32_t crc, size, osc3;
    uint8_t kind;
    bool tap;
    uint8_t r, g, b;
    uint8_t clk;
    uint8_t icons;
    uint8_t motion;
    uint32_t age;
} ClsInfo;
#define CLS_AGE(ones, tens) (0x80000000u | (uint32_t)(ones) | (uint32_t)(tens) << 12)
#define CLS_AGE_NOTENS 0xFFF
enum { CLS_ICO_TAMA = 0, CLS_ICO_DIGI, CLS_ICO_TAMA2, CLS_ICO_MORINO, CLS_ICO_OTCH, CLS_ICO_SANTA };

static inline uint32_t cls_crc32(const void *p, uint32_t n) { return 0; }
static inline uint32_t cls_crc32_add(uint32_t crc, const void *p, uint32_t n) { return 0; }
static inline bool cls_known_size(uint32_t size) { return false; }
static inline const ClsInfo * cls_identify(uint32_t crc, uint32_t size) { return NULL; }
static inline void cls_mod_reset(void) {  }
static inline uint32_t cls_fnv_add(uint32_t h, const void *p, uint32_t n) { return 0; }
static inline const ClsInfo * cls_identify_file(const char *file, uint32_t crc, uint32_t fnv, uint32_t size) { return NULL; }
static inline bool cls_is_mod(const ClsInfo *ci) { return false; }
static inline int cls_dm_version(const ClsInfo *ci) { return -1; }
static inline int cls_known_count(void) { return 0; }
static inline const ClsInfo * cls_known(int i) { return NULL; }

static inline bool cls_open(const ClsInfo *ci, const uint8_t *rom) { return false; }
static inline void cls_close(void) {  }
static inline void cls_reset(void) {  }

static inline void cls_run_us(uint32_t us, uint8_t keys, void (*tone)(uint64_t ns, unsigned hz)) {  }
static inline uint64_t cls_time_ns(void) { return 0; }
static inline unsigned cls_tone_hz(void) { return 0; }
static inline bool cls_screen_on(void) { return false; }


static inline int cls_pad_count(void) { return 0; }
static inline void cls_set_pad(uint8_t down, int cursor) {  }
static inline void cls_pad_state(uint8_t *lamps, uint8_t *held, int *cursor) {  }
static inline void cls_pad_sprite(int k, bool lit, bool held, bool cur, uint16_t *rgb64, uint8_t *alpha64) {  }
static inline void cls_set_pad_art(const uint16_t *rgb, const uint8_t *alpha) {  }
static inline bool cls_motion_wanted(void) { return false; }
static inline bool cls_motion_listening(void) { return false; }
static inline void cls_shake(void) {  }

static inline void cls_case_tap(void) {  }

static inline bool cls_dm_make(const uint8_t *rom, uint32_t size, unsigned species, void *out_state, volatile bool *stop) { return false; }
static inline unsigned cls_dm_state_size(void) { return 0; }
static inline void cls_dm_set(const uint8_t *const roms[4], const uint32_t sizes[4], const void *opp8) {  }
static inline int cls_dm_status(void) { return 0; }
static inline void cls_dm_request(void) {  }
static inline bool cls_dm_test_child(void) { return false; }
static inline int cls_dm_event(int *opp) { return 0; }

static inline void cls_extra(uint8_t bits) {  }
static inline void cls_dt_step(void) {  }

static inline void cls_dp_touch(uint8_t bits) {  }

enum { CLS_PM_UP = 8, CLS_PM_DOWN = 16, CLS_PM_LEFT = 32, CLS_PM_RIGHT = 64 };
static inline void cls_pm_bios(const uint8_t *bios) {  }
static inline void cls_pm_touch(uint8_t bits) {  }
static inline void cls_pm_layout(int n) {  }
static inline bool cls_is_pmini(void) { return false; }
static inline void cls_dp_card(uint32_t us, uint32_t window) {  }
static inline uint32_t cls_dp_card_window(void) { return 0; }
static inline bool cls_dp_reader(void) { return false; }
static inline bool cls_has_figures(void) { return false; }
static inline void cls_figure(uint8_t *data, uint32_t len) {  }
static inline void cls_figure_now(uint8_t *data, uint32_t len) {  }
static inline int cls_figure_state(void) { return 0; }
static inline bool cls_has_bump(void) { return false; }
static inline void cls_tap(void) {  }
static inline int cls_bump(int *event) { return 0; }

static inline bool cls_picture(uint16_t *pic128) { return false; }
static inline void cls_force_picture(void) {  }

static inline void cls_set_palette(const uint16_t *p4) {  }
static inline uint16_t cls_ink(void) { return 0; }
static inline uint16_t cls_paper(void) { return 0; }

static inline void cls_set_skin(const uint16_t *bg, const uint8_t *alpha, const uint16_t (*icons)[16]) {  }

static inline void cls_set_skin_icons20(const uint32_t (*icons)[20]) {  }

static inline int cls_icon_cells(int16_t (*cell)[4]) { return 0; }

static inline int cls_dots(uint8_t *out, int max, int *w, int *h) { return 0; }
static inline uint16_t cls_dot_colour(int v) { return 0; }
static inline bool cls_icon_px(int k, int x, int y) { return false; }
static inline int cls_pet_age(void) { return -1; }

#define CLS_KEY_BG 0x0001
#define CLS_KEY_GH 0x0002
#define CLS_KEY_ION  0x0003
#define CLS_KEY_IOFF 0x0004
static inline void cls_set_keyed(bool on) {  }
static inline void cls_skin_icons_off(bool off) {  }
static inline bool cls_skin_icons_have(void) { return false; }
static inline const uint16_t (*cls_icon_art(void))[16] { return NULL; }


static inline bool cls_clock_get(int *secs) { return false; }
static inline void cls_clock_set(int secs) {  }

static inline bool cls_clock_follow(int board, int *was) { return false; }
static inline void cls_clock_follow_reset(void) {  }
static inline void cls_devil_menu(void) {  }
static inline bool cls_take_exit(void) { return false; }
enum { CLS_EZ_CARE = 1, CLS_EZ_GROW = 2, CLS_EZ_POINTS = 4, CLS_EZ_HOURLY = 8 };
enum { CLS_EZC_CARE = 1, CLS_EZC_GROW, CLS_EZC_READ, CLS_EZC_WRITE };
static inline int cls_ez_tools(void) { return 0; }
static inline uint32_t cls_ez_points_max(void) { return 0; }
static inline int cls_ez(unsigned cmd, uint32_t *value) { return 0; }
static inline bool cls_devil_ez(unsigned cmd) { return false; }
static inline bool cls_is_devil(void) { return false; }
static inline const uint8_t * cls_devil_ram(void) { return NULL; }
static inline void cls_clock_date(int month, int day, int year) {  }

static inline uint32_t cls_snapshot_crc(void) { return 0; }
static inline bool cls_friends_link(void) { return false; }
static inline void cls_friends_unlimited(bool on) {  }
static inline bool cls_snapshot(void) { return false; }
static inline bool cls_write_snapshot(const char *path) { return false; }
static inline bool cls_load(const char *path) { return false; }

#pragma GCC diagnostic pop
