// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// R119. One producer (the GPCE4 worker). The UI can read the diary only
// after the worker has acknowledged pause. No extra RTC, I2C or SD polling.
enum { DC_LOG_ROWS=512 };
typedef struct {
    uint32_t start,clock,limit,span,forecast,alarm,slept,rtc,replay,paid,left,skipped;
    uint8_t reason,minutes,source,key,screen,sound;
    int8_t pct;
} DcLogRow;
static DcLogRow dc_entry,*dc_log,*dc_watch;
static unsigned dc_logged,dc_skipped;
static int64_t dc_watch_end;

static void dc_log_prepare(int64_t start,int64_t limit,uint32_t span,
                           int64_t calc,int32_t clock,const DmcNapInfo *info,bool save){
    dc_entry=(DcLogRow){
        .start=(uint32_t)((start-mix_power.start)/1000),.clock=(uint32_t)clock,
        .limit=(uint32_t)(limit/1000),.span=span/1000,.forecast=(uint32_t)calc,
        .skipped=dc_skipped,.reason=info->end==DMC_NAP_LIMIT ?
            (save ? 9 : limit==900000000 ? 10 : 0) : (unsigned)info->end,
        .minutes=(uint8_t)info->minutes,.pct=(int8_t)s_bat_pct
    };
    dc_skipped=0;
}
static void dc_log_return(bool ok,int64_t resumed,int64_t replay,int64_t end,uint32_t paid,int64_t left){
    if(s_autotest)return;
    if(!dc_logged)
        dc_log=heap_caps_malloc(sizeof(*dc_log)*DC_LOG_ROWS,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    dc_watch=NULL;
    unsigned n=dc_logged++;
    if(!dc_log)return;
    DcLogRow *r=&dc_log[n%DC_LOG_ROWS];
    *r=dc_entry;
    r->rtc=(uint32_t)(replay-resumed);
    r->replay=(uint32_t)(end-replay);
    r->paid=paid/1000;
    r->left=(uint32_t)left;
    if(!ok)return;
    r->source=nest_wake_key ? 2 : nest_timer_wake ? 1 : 3;
    r->key=nest_wake_key;
    r->alarm=nest_alarm_ms;
    r->slept=nest_slept_ms;
    dc_watch=r;
    dc_watch_end=resumed+2000000;
}
static void dc_log_finish(void){
    if(!dc_log || !dc_logged || !s_sd_ok || s_power_req || s_low_exit)return;
    FILE *f=fopen(dc_power_pen?"/sdcard/R119PLOG.CSV":"/sdcard/R119DLOG.CSV","a");
    if(!f)return;
    if(fseek(f,0,SEEK_END)==0){
        if(ftell(f)==0)fputs("board,session_us,seq,total,start_ms,clock_s,pct,limit_ms,stop,minutes,span_ms,forecast_us,alarm_ms,sleep_ms,wake,key,rtc_us,repaid_ms,replay_us,left_us,screen_2s,sound_2s,skipped\n",f);
        static const char *const stops[]={"hour","busy","memory","budget","step","screen","sound","link","handler","save","battery"};
        static const char *const wakes[]={"rejected","timer","key","other"};
        unsigned first=dc_logged>DC_LOG_ROWS?dc_logged-DC_LOG_ROWS:0;
        for(unsigned i=first;i<dc_logged;++i){
            const DcLogRow *r=&dc_log[i%DC_LOG_ROWS];
            if(fprintf(f,"%s,%lld,%u,%u,%u,%u,%d,%u,%s,%u,%u,%u,%u,%u,%s,%u,%u,%u,%u,%u,%u,%u,%u\n",
#if CONFIG_TAMANEST_BOARD_LCD154
                "LCD154",
#else
                "AMOLED216",
#endif
                (long long)mix_power.start,
                i+1,dc_logged,(unsigned)r->start,(unsigned)r->clock,r->pct,(unsigned)r->limit,
                stops[r->reason],r->minutes,(unsigned)r->span,(unsigned)r->forecast,
                (unsigned)r->alarm,(unsigned)r->slept,wakes[r->source],r->key,
                (unsigned)r->rtc,(unsigned)r->paid,(unsigned)r->replay,(unsigned)r->left,
                r->screen,r->sound,(unsigned)r->skipped)<0)break;
        }
    }
    fclose(f);
}
