/* Infrared between two TamaNest boards over ESP-NOW (irlink.c) */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
void irl_game_start(uint32_t mode_flag, uint32_t ctx_ptr, uint8_t kind, TaskHandle_t emu);  /* game uses UART IR */
bool irl_radio_on(void);                          /* the link radio is (being) switched on */
void irl_set_gpio(bool on);                       /* Plus Color / Hexagontchi: marks instead of bytes */
void irl_chunk_begin(uint64_t c0, uint32_t hz);   /* before each tc_run (cycle <-> link time) */
void irl_set_emu_task(TaskHandle_t emu);
void irl_game_end(void);                  /* radio off, core link off (any game) */
uint8_t irl_peer_kind(void);                      /* emulator task only, last accepted payload */
bool irl_busy(void);                      /* bytes are flowing: 1 ms chunks, no naps */
bool irl_hold(void);                      /* this board is ahead: wait before running */
void irl_wait(void);                      /* wait up to a tick or a frame from the partner */
void irl_after_chunk(uint64_t ns, bool trig);
void irl_log(void);                       /* 3 s log line */
