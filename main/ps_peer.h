// SPDX-License-Identifier: GPL-3.0-or-later
// Native P's two-player activities share the IrLAP transport with iD L.
// PLAY has its own multi-drop protocol, including PLAY with only two pets.
#pragma once
#include "ps_wire.h"
#include "id_wire.h"

static inline bool ps_peer_armed(const Emu *e)
{
    if(!id_armed(e))return false;
    const uint8_t *a=e->a0ram;
    if(a[0xdb3])return false;
    if(a[0xe62]==2)return a[0xe63]==2 || a[0xe63]==3; // TAMA iD L
    return a[0xe62]==1 && a[0xe63]>=0x14 && a[0xe63]<=0x16;
}

static inline char ps_peer_wait_mode(const Emu *e)
{
    // Same wait loop and caller layout on the JP and EN P's. Check the
    // caller only at the wait PC, never on an interrupt's nested stack.
    if(!ps_peer_armed(e) || e->pc!=0x02500fc6u || (e->sp&3) ||
       e->sp<0x4000 || e->sp>sizeof e->a0ram-36)return 0;
    uint32_t stack[9];
    memcpy(stack,e->a0ram+e->sp,sizeof stack);
    if(stack[2]!=0x02500a40u)return 0;
    if(e->a0ram[0xe62]==2){
        if(e->a0ram[0xe63]==2)return stack[6]==0x024fe618u && stack[8]==0x024ff444u?'U':0;
        return stack[6]==0x024fe710u?'B':0; // iD L proposal
    }
    switch(e->a0ram[0xe63]){
    case 0x14:
        if(stack[6]==0x024fe55eu)return 'N'; // RECEIVE
        return stack[0]==4?'S':0;            // GIVE: item or shop content
    case 0x15:return stack[6]==0x024fe710u?'A':0; // PROPOSE
    case 0x16:
        if(stack[6]!=0x024fe618u)return 0;
        if(stack[8]==0x024ffa34u)return 'O'; // start a visit
        return stack[8]==0x024ffd0cu?'Q':0;  // say goodbye
    default:return 0;
    }
}

static inline bool ps_online_armed(const Emu *e)
{
    return ps_armed(e) || ps_peer_armed(e);
}
static inline char ps_online_mode(const Emu *e)
{
    char m=ps_wait_mode(e);
    return m?m:ps_peer_wait_mode(e);
}
