#ifndef TN_DPOWER_PORT_H
#define TN_DPOWER_PORT_H
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
bool dp_init(const uint8_t *rom,size_t size);
void dp_release(void);
bool dp_run_us(uint32_t us);
void dp_keys(uint8_t mask);
void dp_display(uint8_t pix[512]);
bool dp_lcd_on(void);
bool dp_home(void);
bool dp_step_ready(void);
unsigned dp_card_phase(void);
uint32_t dp_tone(void);
uint32_t dp_state_size(void);
void dp_save(uint8_t *out);
bool dp_load(const uint8_t *in,uint32_t n);
uint16_t dp_pc(void);
uint8_t dp_fault_opcode(void);
#ifdef __cplusplus
}
#endif
#endif
