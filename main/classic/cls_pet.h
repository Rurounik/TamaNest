/* The classic pet's picture from the dot matrix (cls_pet.c, 2026-12-15) */
#pragma once
#include <stdint.h>
#include <stdbool.h>
#define CLP_MAX 32                                 /* largest pet in dots */
typedef struct { uint8_t w, h, x, y; uint8_t v[CLP_MAX * CLP_MAX]; } ClpCut;   /* dots: shade 0 (none) .. 3 */
/* one dot frame (shades 0..3, W x H dots) with its time; true + *cut when the pet was found walking in it */
bool clp_feed(const uint8_t *dots, int W, int H, int64_t t_us, ClpCut *cut);
void clp_reset(void);
