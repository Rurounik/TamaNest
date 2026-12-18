/* v3cpu.h - Tamagotchi Connection V3 (Sunplus SPLB32, a 6502) in C, ported from BrickEmuPy (azya52, CC0):
 * cores/SPLB32.py, peripherals/HT24LC08.py (EEPROM), direct_input.py (keys). Time in ticks of 1/128 cycle
 * (4 MHz main clock, the 32768 Hz clock is exactly 15625 ticks), so the timers count as the Python floats did.
 * Author: mameise */
#ifndef URA_CPU_H
#define URA_CPU_H
#include <stdint.h>
#define URA_CLOCK 4000000u
#define URA_TICKS 128u                      /* ticks per cycle */
#define URA_EE_SIZE 2048u
#define URA_DPRAM 0x200u
void vintage_ura_init(const uint8_t *rom, uint32_t size);   /* rom stays where it is (flash) */
void vintage_ura_reset(void);
void vintage_ura_release(void); /* R45: after the owner task has stopped */
uint64_t vintage_ura_run(uint64_t ticks);           /* runs at least ticks, returns the ticks run */
uint32_t vintage_ura_step(void);                    /* one instruction (or one 32 kHz step while stopped), its ticks */
void vintage_ura_set_keys(uint32_t mask);           /* bit 0 left (A), 1 middle (B), 2 right (C) */
const uint8_t *vintage_ura_vram(int *mode);         /* the LCD RAM (0x200 bytes); mode 0 off, 1 on, 2 all on */
const uint8_t *vintage_ura_present_vram(int *mode); /* stable LCD sample, bounded wait (host-only) */
uint32_t vintage_ura_tone_hz(void);                 /* square tone of the buzzer now, 0 = quiet */
uint8_t *vintage_ura_eeprom(void);
const uint8_t *vintage_ura_state_ee(const uint8_t *b);   /* test21 */                  /* 2 KB */
int vintage_ura_eeprom_dirty(int clear);
uint32_t vintage_ura_state_size(void);
void vintage_ura_state_save(uint8_t *b);
int vintage_ura_state_load(const uint8_t *b, uint32_t n);
void vintage_ura_ir_rx(const uint8_t *d, int n);   /* infrared: bytes from the other toy */
int vintage_ura_ir_tx(uint8_t *out, int max);       /* infrared: bytes this toy sent (taken out) */
uint8_t *vintage_ura_ram(void);                     /* 0x4C0 bytes from address 0x40 */
/* debug */
uint32_t vintage_ura_pc(void); void vintage_ura_regs(uint8_t r[5], uint8_t f[6]); uint32_t vintage_ura_bank(void);
#endif
