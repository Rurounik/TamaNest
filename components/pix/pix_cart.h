// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdbool.h>
#include "core/pix_machine.h"

#define PX_FP_WAVE2 0xac3a69b5u
#define PX_FP_PARTY 0x7f929ca3u
static inline bool px_header(uint32_t word, long size) {
    return word == 0x37434e53u && size == PIX_FLASH_BYTES; /* SNC7 */
}
static inline uint32_t px_id(uint32_t fp) {
    return fp == PX_FP_WAVE2 ? PIX_ROM_ID_V3 : fp == PX_FP_PARTY ? PIX_ROM_ID_PARTY : 0;
}

typedef enum { PX_OK, PX_UNKNOWN, PX_SD, PX_MEMORY, PX_SAVE, PX_CPU } PxResult;
typedef struct PxCart PxCart;
// The core is a singleton. Call only on the worker or while it is paused.
PxResult px_open(PxCart **out, const char *path, uint32_t fp, const char *save,
                 uint32_t sample_rate, int64_t now);
// Optional 4-byte-aligned storage, exclusive until px_close. Never freed here.
PxResult px_open_with_ram(PxCart **out, const char *path, uint32_t fp, const char *save,
                          uint32_t sample_rate, int64_t now, void *ram, unsigned bytes);
PxResult px_frame(PxCart *cart, unsigned keys);
PxResult px_status(const PxCart *cart);
bool px_save(PxCart *cart, int64_t now);
bool px_export(PxCart *cart, const char *path, int64_t now);
unsigned px_page_reads(const PxCart *cart);
void px_close(PxCart *cart);
void px_camera(PxCart *cart, const uint16_t *rgb, int w, int h);
void px_solid(PxCart *cart, uint16_t colour);
unsigned px_resident(const PxCart *cart);
