#pragma once
#include <stdint.h>
/* Animated GIF reader (SCREENSHOTS menu: GIF thumbnails and playback). Frames come out scaled down (one sample per
 * output pixel, centred) to fit ow x oh, keeping the shape; the rest of the picture is black. avoid: a colour that
 * must not appear in the output (it gets its lowest green bit flipped). */
typedef struct GifIn GifIn;
GifIn *gif_in_open(const char *path, int ow, int oh, uint16_t avoid);
/* next frame into out (ow x oh RGB565) and its time in 1/100 s: 1 = a frame, 0 = the end (the next call starts again
 * at the first frame), -1 = the file cannot be read */
int gif_in_next(GifIn *g, uint16_t *out, int *delay_cs);
void gif_in_close(GifIn *g);
