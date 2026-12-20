/* Retired API: declarations only for inert shared UI; no Classic engine. */
#pragma once
#include <stddef.h>
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-parameter"

#pragma once
#include <stdint.h>
#include <stdbool.h>
#define CLP_MAX 32
typedef struct { uint8_t w, h, x, y; uint8_t v[CLP_MAX * CLP_MAX]; } ClpCut;

static inline bool clp_feed(const uint8_t *dots, int W, int H, int64_t t_us, ClpCut *cut) { return false; }
static inline void clp_reset(void) {  }

#pragma GCC diagnostic pop
