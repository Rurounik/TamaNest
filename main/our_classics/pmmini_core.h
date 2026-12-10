#ifndef TN_PMMINI_CORE_H
#define TN_PMMINI_CORE_H
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#define PMM_ROM_SIZE 524288u
#define PMM_ROM_CRC 0xc0460385u
#define PMM_BIOS_SIZE 4096u
#define PMM_BIOS_CRC 0xaed3c14du
#define PMM_PIXELS (96u*64u)
#define PMM_STATE_SIZE 44014u
bool pmm_core_start(uint8_t *rom,const uint8_t *bios);
void pmm_core_stop(void);
/* Native BIOS soft reset, retaining guest clock, RAM and EEPROM; call only with worker stopped. */
bool pmm_core_restart(void);
void pmm_core_keys(uint8_t mask);
/* One native 72 Hz frame. Returns -1 for invalid timing, 0 for silence,
 * 1 for audio activity. Caller owns output and PokeMini context. */
int pmm_core_frame(uint8_t *out);
void pmm_core_video(uint8_t *out);
bool pmm_core_save(uint8_t *out);
bool pmm_core_load(uint8_t *in);
void pmm_audio_enable(bool on);
/* Modes 0..2: native PCM, Filtered and Enhanced (timer-driven synthesis).
 * UI sets mode; the native audio callback owns synthesis state. */
void pmm_audio_set_mode(unsigned mode);
unsigned pmm_audio_mode(void);
unsigned pmm_audio_tone_mode(void);
int16_t pmm_audio_tone_sample(unsigned mode,int hz,int volume);
bool pmm_audio_active(void);
bool pmm_audio_pending(void);
size_t pmm_audio_read(int16_t *out,size_t n);
void pmm_audio_stats(uint32_t *underruns,uint32_t *dropped);
void pmm_audio_counts(uint32_t *native,uint32_t *output);
bool pmm_capture_arm(void);
int pmm_capture_save(const char *native_path,const char *output_path);
#endif
