/* Status-bar food icons read from the player's own ROM (2026-12-21).
 * The colour games keep their pictures as: w, h, colour count (16-bit), 01 ff, colours (big-endian, 07e0 first =
 * see-through), then 4-bit pixels (8-bit when more than 16 colours). The food icons and the status screen's
 * background are found by a checksum of their bytes, so nothing of the game's art is stored in TamaNest. */
#pragma once
#include <stdint.h>
#include <stdbool.h>

typedef struct {
    uint8_t n;                    /* food icons found: 4 (one per slot), 1 (the same icon for every slot), 0 = none */
    bool under;                   /* the game draws the food over the empty slot (P's, 4U) */
    bool empty_ok;                /* the empty slot was found too */
    uint16_t ic[4][16][16];       /* RGB565 as shown, 0 = see-through */
    uint16_t empty[16][16];
    const char *name;             /* which set (for the log) */
} FoodRom;

/* blk = the ROM's 64 KB blocks (NULL = erased), size = ROM size in bytes. Returns true if food icons were found. */
bool food_rom_find(const uint8_t *const *blk, uint32_t size, FoodRom *out);
