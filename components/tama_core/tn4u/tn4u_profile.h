/* SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once
#include "tn4u_idle.h"
/* Profiles are generated on the PC from the user's exact ROM, never by the guest task. */
bool tn4u_profile_load(const char *rom_path, tn4u_room *room, uint32_t *root, uint32_t *browser);
/* Native profile is non-NULL only for a verified internal fingerprint. */
bool tn4u_profile_load_native(const char *rom_path,tn4u_room *room,uint32_t *root,uint32_t *browser,const tn4u_native_profile **native);
