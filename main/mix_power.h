// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Test build only. Accumulate in RAM. No periodic SD traffic, extra wakeups,
// ROM names or save data. The elapsed times do not measure electrical current.
typedef struct {
    int64_t start;
    uint64_t slept;
    unsigned count, longest, keys, timers, rejected;
    int pct, mv;
    bool usb;
} MixPower;
static MixPower mix_power;
static bool dc_power_pen;

static void mix_power_begin(void)
{
#if !CONFIG_TAMANEST_BOARD_LCD154
    mix_trace_n = 0;
#endif
    nest_dac_idle=nest_dac_vmid=nest_dac_skip=nest_dac_fault=0;
    // A previous game may have used motion. Reapply standby once at
    // game entry, never add polling or periodic I2C wakeups.
    nest_idle_chips();
    mix_power = (MixPower){ .start=esp_timer_get_time(), .pct=s_bat_pct,
        .mv=battery_mv(), .usb=s_bat_chg || nest_usb_online() || battery_usb_power() };
}
static void mix_power_note(bool ok, unsigned ms)
{
    if (!ok) { ++mix_power.rejected; return; }
    ++mix_power.count;
    mix_power.slept += ms;
    if (ms > mix_power.longest) mix_power.longest = ms;
    if (nest_wake_key) ++mix_power.keys;
    else if (nest_timer_wake) ++mix_power.timers;
}
static void mix_power_finish(void)
{
    // Only after the normal save has completed. Preserve past test runs.
    if (!s_sd_ok || s_power_req || s_low_exit || !mix_power.start ||
        (!mix_power.count && !mix_power.rejected)) return;
    int64_t elapsed = (esp_timer_get_time() - mix_power.start)/1000;
    bool usb = mix_power.usb || s_bat_chg || nest_usb_online() || battery_usb_power();
    int end_mv = battery_mv();
    FILE *f=fopen(s_dmc_active ? (dc_power_pen ? "/sdcard/R120PENC.CSV" : "/sdcard/R120DMC.CSV") :
                  s_t18 ? "/sdcard/R120T18.CSV" : s_color_rtc==COLOR_RTC_ID ? "/sdcard/R120ID.CSV" :
                  s_color_rtc==COLOR_RTC_IDM ? "/sdcard/R120IDM.CSV" :
                  s_color_rtc==COLOR_RTC_IDL_15 ? "/sdcard/R12015.CSV" :
                  s_color_rtc==COLOR_RTC_IDL_SP ? "/sdcard/R120SP.CSV" :
                  s_color_rtc==COLOR_RTC_PLUS ? "/sdcard/R120PLUS.CSV" :
                  s_color_rtc==COLOR_RTC_HEXA ? "/sdcard/R120HEXA.CSV" :
                  s_color_rtc>=COLOR_RTC_IDL_JP ? "/sdcard/R120IDL.CSV" :
                  s_color_rtc==COLOR_RTC_4UP ? "/sdcard/R1204UP.CSV" :
                  s_color_rtc==COLOR_RTC_4U ? "/sdcard/R1204U.CSV" :
                  s_color_rtc==COLOR_RTC_PS ? "/sdcard/R120PS.CSV" : "/sdcard/R120MIX.CSV","a");
    if (!f) return;
    if (fseek(f,0,SEEK_END)==0) {
        if (ftell(f)==0)
            fputs("board,elapsed_ms,sleep_ms,naps,max_ms,keys,timers,rejected,start_pct,end_pct,start_mV,end_mV,usb_seen,mic_ok,imu_ok,pins_ok,cpu_pd_cfg,dac_idle,dac_vmid,dac_skip,dac_fault,dma_largest\n",f);
#if CONFIG_TAMANEST_BOARD_LCD154
        const char *board="LCD154";
#else
        const char *board="AMOLED216";
#endif
        unsigned dma=0, pd=0;
#ifdef ESP_PLATFORM
        dma=(unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL|MALLOC_CAP_DMA);
#if CONFIG_PM_POWER_DOWN_CPU_IN_LIGHT_SLEEP
        pd=1;
#endif
#endif
        fprintf(f,"%s,%lld,%llu,%u,%u,%u,%u,%u,%d,%d,%d,%d,%d,%d,%d,%d,%u,%u,%u,%u,%u,%u\n",
                board,(long long)elapsed,(unsigned long long)mix_power.slept,
                mix_power.count,mix_power.longest,mix_power.keys,mix_power.timers,
                mix_power.rejected,mix_power.pct,s_bat_pct,mix_power.mv,end_mv,
                usb,nest_mic_idle,nest_imu_idle,nest_pins_ok,
                pd,nest_dac_idle,nest_dac_vmid,nest_dac_skip,nest_dac_fault,dma);
    }
    fclose(f);
#if !CONFIG_TAMANEST_BOARD_LCD154
    // Match to the summary using session duration. The trace is appended
    // after the save, never in the timer or GPIO wake path.
    if (!s_mix_audio || !mix_trace_n) return;
    f = fopen("/sdcard/R120NAP.CSV","a");
    if (!f) return;
    if (fseek(f,0,SEEK_END)==0) {
        if (ftell(f)==0)
            fputs("elapsed_ms,slot,plan_ms,sleep_ms,wake,start_pct,end_pct,start_mV,end_mV\n",f);
        unsigned first = mix_trace_n > MIX_TRACE_LEN ? mix_trace_n - MIX_TRACE_LEN : 0;
        for (unsigned i = first; i < mix_trace_n; ++i) {
            const MixInterval *p = &mix_trace[i % MIX_TRACE_LEN];
            fprintf(f,"%lld,%u,%u,%u,%u,%d,%d,%d,%d\n",(long long)elapsed,i+1,
                    p->plan_ms,p->slept_ms,p->wake,p->pct0,p->pct1,p->mv0,p->mv1);
        }
    }
    fclose(f);
#endif
}
