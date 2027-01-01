// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Identify the exact hardware plus firmware pair before sharing the
// seconds-based scheduler. The Station and Designer also use S1C33.
typedef enum { COLOR_RTC_OFF, COLOR_RTC_PS, COLOR_RTC_4U, COLOR_RTC_4UP } ColorRtc;
static inline ColorRtc color_rtc_kind(const Emu *e,uint32_t rv)
{
    if(!e || e->dev.ps_unit || e->dev.ttbr_reset!=0x02400000u)return COLOR_RTC_OFF;
    if(!e->dev.nfc_pn512)return rv==0x024fdfe6u?COLOR_RTC_PS:COLOR_RTC_OFF;
    return rv==0x024c680au?COLOR_RTC_4U:rv==0x024f6256u?COLOR_RTC_4UP:COLOR_RTC_OFF;
}
