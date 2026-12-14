/* Retired Wavie Classic API: inert shared-UI type compatibility only. */
#include <stddef.h>
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-parameter"

#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

enum { FL_IDLE, FL_SELECT, FL_COMMAND, FL_RUN, FL_SAVE, FL_ERROR };


static inline void fl_cpu_start(const uint8_t *rom, size_t size, bool unlimited) {  }
static inline void fl_cpu_stop(void) {  }
static inline bool fl_set_unlimited(bool unlimited) { return false; }
static inline bool fl_cpu_service(uint64_t cycles, bool (*snap)(void)) { return false; }


static inline bool fl_on(void) { return false; }
static inline int fl_phase(void) { return 0; }
static inline bool fl_busy(void) { return false; }
static inline uint32_t fl_seed(void) { return 0; }
static inline const char * fl_error(void) { return "RETIRED"; }


static inline int fl_ui_begin(void) { return -1; }
static inline int fl_ui_rows(char *title, size_t tn, char rows[][32], uint8_t *chars, int max, char *info, size_t in) { return 0; }
static inline bool fl_char_size(unsigned c, int *w, int *h) { return false; }
static inline int fl_char_pixel(unsigned c, int x, int y) { return -1; }
static inline int fl_ui_choose(int row) { return -1; }
static inline bool fl_ui_back(void) { return false; }
static inline void fl_ui_cancel(void) {  }
static inline bool fl_ui_save(uint32_t save_crc, bool (*write)(void)) { return false; }
static inline bool fl_recover(uint32_t save_crc) { return false; }
#pragma GCC diagnostic pop
