#ifndef TN_MINI191X_H
#define TN_MINI191X_H
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
/* GPL191X, 1.5 MHz oscillator. Tick = 1/1024 oscillator cycle. */
bool vintage_dt_init(const uint8_t *rom,size_t size);
void vintage_dt_display(uint8_t pixels[960]);
bool vintage_dt_lcd_on(void);
uint8_t vintage_dt_wave_state(void);
uint8_t vintage_dt_wave_elapsed(void);
uint8_t vintage_dt_wave_result(void);
bool vintage_dt_wave_pin_enabled(void);
uint16_t vintage_dt_step_timer(void);
bool vintage_dt_step_input_ready(void);
bool vintage_mini_init(const uint8_t *rom,size_t size);
bool vintage_mini_run(uint32_t ticks);
void vintage_mini_keys(uint8_t mask);
void vintage_mini_display(uint8_t pixels[256]);
uint32_t vintage_mini_tone(void);
uint32_t vintage_mini_state_size(void);
void vintage_mini_save(uint8_t *out);
bool vintage_mini_load(const uint8_t *in,uint32_t n);
uint16_t vintage_mini_pc(void);
uint8_t vintage_mini_fault_opcode(void);
#endif
