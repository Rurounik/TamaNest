/* SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once
#include <stdbool.h>
#include "tc.h"
void tn4u_ble_begin(Emu *e, const char *rom_path);
void tn4u_dress_follow(bool listen);
char tn4u_online_offer(Emu *e);
bool tn4u_online_idle(Emu *e);
void tn4u_ble_service(Emu *e, long long now);
void tn4u_ble_end(void);
bool tn4u_ble_touch_allowed(void);
void tn4u_ble_touch_gate(bool enabled);
void tn4u_ble_touch(bool down, unsigned long long now);
void tn4u_ble_cancel(void);
void tn4u_ble_bump_request(long long now);
bool tn4u_ble_busy(void);
bool tn4u_ble_sleep_ready(void);
