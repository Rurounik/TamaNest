/* SCREENSHOTS: a PNG made on the fly (see png_out.c). */
#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef bool (*po_row_fn)(void *ctx, int y, uint8_t *rgb);              /* fill row y (top first): w x RGB */
typedef bool (*po_write_fn)(void *ctx, const uint8_t *d, uint32_t n);   /* send n bytes; false = stop */

/* w x h RGB picture -> PNG bytes through wr. False if a row or a write failed. */
bool png_out(int w, int h, po_row_fn row, po_write_fn wr, void *ctx);
