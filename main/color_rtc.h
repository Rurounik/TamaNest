// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Match both bus and ROM. Plus Color and iD share the memory map
// but have different standby code, oscillator and IR hardware.
typedef enum {
    COLOR_RTC_OFF, COLOR_RTC_PS, COLOR_RTC_4U, COLOR_RTC_4UP,
    COLOR_RTC_ID, COLOR_RTC_IDM, COLOR_RTC_IDL_JP, COLOR_RTC_IDL_V50,
    COLOR_RTC_IDL_EN, COLOR_RTC_IDL_15, COLOR_RTC_IDL_SP,
    COLOR_RTC_PLUS, COLOR_RTC_HEXA, COLOR_RTC_COUNT
} ColorRtc;
typedef struct { uint32_t reset,halt; uint16_t hunger,phase; } ColorRtcProfile;
// Only the second, stable HALT is eligible on iD and iD L. The first still
// performs CMU writes on its next interrupt. iD and iD L store pet data in DSTRAM. P's and 4U use A0RAM.
static const ColorRtcProfile color_clocks[COLOR_RTC_COUNT]={
    [COLOR_RTC_PS]      ={0x024fdfe6,0x0240bccc,0x12ac,0x1456},
    [COLOR_RTC_4U]      ={0x024c680a,0x0240acfc,0x12a9,0x151a},
    [COLOR_RTC_4UP]     ={0x024f6256,0x0240adc0,0x11a1,0x1426},
    [COLOR_RTC_ID]      ={0x00c907fa,0x00c07024,0x01a5,0x006e},
    [COLOR_RTC_IDM]     ={0x00c939ea,0x00c07260,0x01a5,0x006e},
    [COLOR_RTC_IDL_JP]  ={0x024ca8fe,0x02407e78,0x0221,0x00e2},
    [COLOR_RTC_IDL_V50] ={0x024ca942,0x02407eba,0x0225,0x00e2},
    [COLOR_RTC_IDL_EN]  ={0x024caa72,0x02407fee,0x0225,0x00e2},
    [COLOR_RTC_IDL_15]  ={0x024bd18a,0x02408138,0x0201,0x00e2},
    [COLOR_RTC_IDL_SP]  ={0x024c14f6,0x024080f8,0x0201,0x00e2},
    [COLOR_RTC_PLUS]    ={0x00c2f0ec,0x00c37b38,0x0125,0x00b6},
    [COLOR_RTC_HEXA]    ={0x00c4215e,0x00c4ad76,0x0129,0x00c0}
};
static inline ColorRtc color_rtc_kind(const Emu *e,uint32_t rv)
{
    if(!e || e->dev.ps_unit)return COLOR_RTC_OFF;
    for(unsigned i=1;i<COLOR_RTC_COUNT;i++){
        if(color_clocks[i].reset!=rv)continue;
        const bool gpio=i>=COLOR_RTC_PLUS;
        if(!!e->dev.ir_gpio!=gpio)continue;
        if(gpio && (e->dev.ir_gpio_rx_bit!=5 ||
                    !!e->dev.debug_strap_high!=(i==COLOR_RTC_PLUS)))continue;
        const bool id=gpio || i==COLOR_RTC_ID || i==COLOR_RTC_IDM;
        const bool nfc=i==COLOR_RTC_4U || i==COLOR_RTC_4UP;
        if(e->dev.ttbr_reset==(id?0x00c00000u:0x02400000u) &&
           !!e->dev.nfc_pn512==nfc)return (ColorRtc)i;
    }
    return COLOR_RTC_OFF;
}
