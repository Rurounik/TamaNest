#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#ifdef __cplusplus
extern "C" {
#endif
#include "r48_version.h"
#define DEVIL_SAVE_BYTES 2428u
typedef struct devil_session devil_session;
typedef void (*devil_midi_cb)(int id,unsigned ticks);
void devil_set_midi(devil_session *d,devil_midi_cb cb);
typedef void (*devil_tone_cb)(uint64_t cycles, uint8_t midi, void *arg);
/* Image remains owned by the caller and immutable for the session lifetime. */
devil_session *devil_open(const uint8_t *image,size_t size,const uint8_t sha[32]);
void devil_close(devil_session *d);
void devil_buttons(devil_session *d,uint8_t keys);
void devil_set_speed(devil_session *d,bool fast);
bool devil_fast(const devil_session *d);
void devil_set_voice(devil_session *d,bool java);
bool devil_java(const devil_session *d);
void devil_menu_key(devil_session *d);
void devil_app_resume(devil_session *d);
bool devil_take_exit(devil_session *d);
bool devil_guide(const devil_session *d);
bool devil_offline(const devil_session *d);
void devil_offline_enable(devil_session *d,bool on,uint32_t now);
unsigned devil_pending_minutes(const devil_session *d);
void devil_stamp(devil_session *d,uint32_t now);
bool devil_elapsed(devil_session *d,uint32_t now);
unsigned devil_advance(devil_session *d,unsigned cap);
uint64_t devil_cycles(const devil_session *d);
uint64_t devil_generation(const devil_session *d);
bool devil_visual_ready(const devil_session *d);
const uint32_t *devil_rows(const devil_session *d);
uint8_t devil_icons(const devil_session *d);
uint8_t devil_pitch(const devil_session *d);
bool devil_eztools(devil_session *d,unsigned cmd);
bool devil_fault(const devil_session *d);
unsigned devil_pc(const devil_session *d);
unsigned devil_opcode(const devil_session *d);
unsigned devil_minsp(const devil_session *d);
size_t devil_run(devil_session *d,uint64_t target,devil_tone_cb cb,void *arg);
/* Single current-revision checkpoint. Invalid or missing file = new game. */
bool devil_restore(devil_session *d,const char *path);
bool devil_save(devil_session *d,const char *path);
/* TamaNest 2026-12-15: the checkpoint in memory (DEVIL_SAVE_BYTES), for TamaNest's save code */
bool devil_snapshot(devil_session *d,uint8_t *out);
bool devil_restore_bytes(devil_session *d,const uint8_t *b);
/* TamaNest 2026-12-15: the game's RAM (4096 nibbles), for its clock (0x080/0x081 hour tens/ones 24 h,
 * 0x039/0x037 minute tens/ones, 0x038/0x035 second tens/ones) */
uint8_t *devil_ram(devil_session *d);
bool devil_reset_game(devil_session **d,const uint8_t *image,size_t size,const uint8_t sha[32],const char *path);
#ifdef __cplusplus
}
#endif
