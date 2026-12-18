/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef TN4U_IDLE_H
#define TN4U_IDLE_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
/* Read-only native room-state discovery. Fail closed when a layout is unknown. */
typedef uint16_t (*tn4u_code_read)(void *ctx,uint32_t addr);
typedef struct { uint16_t idle,view,icon,comm,notice; } tn4u_room;
bool tn4u_room_find(tn4u_room *out,tn4u_code_read rd,void *ctx,uint32_t reset);
/* Exact model-specific native state. Never populate these from a sidecar. */
typedef struct {
 const char *name;
 tn4u_room room;
 uint32_t root,browser,spot_return,app_return;
 uint16_t stage,sick,sitter,display,session,bump_count;
} tn4u_native_profile;
unsigned tn4u_native_mode(const tn4u_native_profile *p,const uint8_t *ram,size_t n,uint32_t sp);
bool tn4u_native_eligible(const tn4u_native_profile *p,const uint8_t *ram,size_t n);
uint32_t tn4u_native_bump_count(const tn4u_native_profile *p,const uint8_t *ram,size_t n);
/* Only for exact R07 profile; native stack/session evidence, no screen guesses. */
bool tn4u_room_r07(const tn4u_room *p,uint32_t browser);
unsigned tn4u_native_mode_r07(const uint8_t *ram,size_t n,uint32_t sp);
bool tn4u_room_r07_eligible(const uint8_t *ram,size_t n);
bool tn4u_room_idle(const tn4u_room *p,const uint8_t *ram,size_t n);
/* 4U+ reader/browser call discovery. No host-side installation or ROM writes. */
uint32_t tn4u_browser_return(tn4u_code_read rd,void *ctx,uint32_t reset);
bool tn4u_browser_active(uint32_t ret,const uint8_t *ram,size_t n,uint32_t sp);
#endif
