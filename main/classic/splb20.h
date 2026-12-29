/* Native SPLB20 for the crystal-clock VPets. Hardware reference: azya52,
 * BrickEmuPy cores/SPLB20.py and SPLB20Sound.py (CC0-1.0). No game data. */
#pragma once
#include <stdint.h>
#include <stdbool.h>
#define SPL_ROM_BYTES 32768u
typedef struct {
    /* No pointers or board types in a checkpoint. One time unit = 1/2048 cycle,
       so the 32 kHz oscillator stays exact at all four master frequencies. */
    uint32_t rem, overshoot, counter, half, fast;
    uint16_t pc;
    uint8_t sp, a, x, p, pending, stopped, tc, keys, sound, illegal;
    uint8_t lcd[64], io[16], ram[128], data[2048];
} SplState;
typedef struct {
    SplState s;
    const uint8_t *rom;
    uint32_t clock;
    uint8_t pullup;
} SplCore;
void spl_reset(SplCore *c, const uint8_t *rom, unsigned clock, uint8_t pullup);
bool spl_valid(const SplState *s, unsigned clock);
unsigned spl_hz(const SplCore *c);
void spl_run(SplCore *c, uint32_t us, uint8_t down, uint64_t start_ns,
             void (*tone)(uint64_t, unsigned));
