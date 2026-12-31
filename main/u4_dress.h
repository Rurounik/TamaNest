/* SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

/* UI-owned. Never put a room number or ticket in the guest, saves or NVS.
 * The first contact releases both radios and TLS heaps for the minigame. */
static struct {
    int64_t until;
    char mode, pin[7], key[33];
} u4_dress;

static inline void u4_forget(void)
{
    memset(&u4_dress,0,sizeof u4_dress);
}

static inline bool u4_remember(char mode,const char *pin,const char *key,int64_t now)
{
    if((mode!='d' && mode!='r') || strlen(pin)!=6 || strlen(key)!=32)return false;
    for(int i=0;i<6;i++)if(pin[i]<'0' || pin[i]>'9')return false;
    for(int i=0;i<32;i++)if(!((key[i]>='0' && key[i]<='9') ||
                               (key[i]>='a' && key[i]<='f')))return false;
    memcpy(u4_dress.pin,pin,7);
    memcpy(u4_dress.key,key,33);
    u4_dress.mode=mode=='d'?'s':'l';
    u4_dress.until=now+240000000LL;
    return true;
}

static inline bool u4_returning(char mode)
{
    return mode && mode==u4_dress.mode;
}

static inline bool u4_rejoin(char mode,char pin[7],int64_t now)
{
    if(!u4_returning(mode) || now>=u4_dress.until){
        u4_forget();
        return false;
    }
    memcpy(pin,u4_dress.pin,7);
    return true;
}

// Guest task. Leave TOUCH on the game's own screen. Only its short NFC
// timeout is parked. Home, BLE and BUMP do not use this window.
typedef struct { int64_t end,seen; char mode; } U4Window;
static inline bool u4_wait(U4Window *w,char mode,int64_t now,bool back)
{
    if(!mode || mode=='r'){
        if(mode=='r' || now-w->seen>350000)w->mode=0;
        return false;
    }
    if(w->mode!=mode){
        w->mode=mode;
        w->end=now+20000000;
    }
    w->seen=now;
    if(back)w->end=0;
    return now<w->end;
}
