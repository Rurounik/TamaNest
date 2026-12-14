#ifndef TN_6502_API_H
#define TN_6502_API_H
/* These exact public signatures avoid leaking vendor FLAG_* macros into the
 * original TamaNest Colour translation unit. */
#include <stdint.h>
#include <stdbool.h>
bool vintage_t7_init(void);
int vintage_t7_is_friends(void);
void vintage_t7_release(void);
uint32_t vintage_t7_step_cycles(uint32_t target_cycles);
void vintage_t7_get_display(uint8_t *out);
void vintage_t7_get_icons(uint8_t *out);
void vintage_t7_set_buttons(uint8_t mask);
uint32_t vintage_t7_serialize_state(uint8_t *buf,uint32_t bufsize);
bool vintage_t7_deserialize_state(const uint8_t *buf,uint32_t bufsize);
void vintage_t7_eeprom_flush(void);
void vintage_t7_figure_set(uint8_t id);
void vintage_t7_ir_bridge_enable(int on);
void vintage_t7_snd_capture(int on);
void vintage_t7_snd_config(uint32_t emu_hz,uint32_t sample_rate);
void vintage_t7_snd_set_mode(int on);
uint32_t vintage_t7_snd_tone_hz(uint8_t *level);
#endif
