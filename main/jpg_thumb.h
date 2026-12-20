#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Decode a baseline JPEG (starting at data[0]) into RGB565 at most maxw x maxh (shrunk by 2, 4 or 8 if bigger).
 * out holds maxw * maxh pixels; the picture is w x h, row stride w. */
bool jpg_thumb(const uint8_t *data, size_t n, uint16_t *out, int maxw, int maxh, int *w, int *h);
