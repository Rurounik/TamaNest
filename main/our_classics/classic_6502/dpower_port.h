#ifndef TN_DPOWER_PORT_H
#define TN_DPOWER_PORT_H
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
bool vintage_dp_init(const uint8_t *rom,size_t size);
void vintage_dp_release(void);
bool vintage_dp_run_us(uint32_t us);
void vintage_dp_keys(uint8_t mask);
void vintage_dp_display(uint8_t pix[512]);
bool vintage_dp_lcd_on(void);
bool vintage_dp_home(void);
bool vintage_dp_step_ready(void);
unsigned vintage_dp_card_phase(void);
uint32_t vintage_dp_tone(void);
uint32_t vintage_dp_state_size(void);
void vintage_dp_save(uint8_t *out);
bool vintage_dp_load(const uint8_t *in,uint32_t n);
uint16_t vintage_dp_pc(void);
uint8_t vintage_dp_fault_opcode(void);
#ifdef __cplusplus
}
#endif
#endif
