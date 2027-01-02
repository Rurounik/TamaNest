// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Worker writes under exclusive ownership. Flush on existing pauses only.
enum { DC_LOG_ROWS=512 };
typedef struct {
    uint32_t start,clock,limit,span,forecast,alarm,slept,rtc,replay,paid,skipped;
    uint32_t margin,checkpoint,end_clock;
    uint64_t left;
    int32_t rtc_diff_ms,adjust_ms;
    unsigned recoveries;
    uint8_t sync_on,rtc_sample;
    uint16_t minutes;
    uint8_t reason,source,key,screen,sound,points,used,saved;
    int8_t pct;
} DcLogRow;
static DcLogRow dc_entry,*dc_log,*dc_watch;
static unsigned dc_logged,dc_dumped,dc_skipped;
static int64_t dc_watch_end;

static void dc_log_prepare(int64_t start,int64_t limit,int64_t span,
                           int64_t calc,int32_t clock,const DmcNapInfo *info,unsigned points,int64_t margin){
    dc_entry=(DcLogRow){
        .start=(uint32_t)((start-mix_power.start)/1000),.clock=(uint32_t)clock,
        .limit=(uint32_t)(limit/1000),.span=(uint32_t)(span/1000),.forecast=(uint32_t)calc,
        .skipped=dc_skipped,.reason=info->end==DMC_NAP_LIMIT ?
            (limit<43200000000LL ? 9 : 0) : (unsigned)info->end,
        .minutes=(uint16_t)info->minutes,.pct=(int8_t)s_bat_pct,
        .points=(uint8_t)points,.margin=(uint32_t)(margin/1000)
    };
    dc_skipped=0;
}
static void dc_log_return(bool ok,int64_t resumed,int64_t replay,int64_t end,uint64_t paid,
                          int64_t left,unsigned used,int32_t clock){
    if(s_autotest)return;
    if(!dc_log)
        dc_log=heap_caps_malloc(sizeof(*dc_log)*DC_LOG_ROWS,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    dc_watch=NULL;
    if(!dc_log)return;
    unsigned n=dc_logged++;
    DcLogRow *r=&dc_log[n%DC_LOG_ROWS];
    *r=dc_entry;
    r->rtc=(uint32_t)(replay-resumed);
    r->replay=(uint32_t)(end-replay);
    r->paid=(uint32_t)(paid/1000);
    r->left=(uint64_t)left;
    r->used=(uint8_t)used;
    r->end_clock=(uint32_t)clock;
    if(!ok)return;
    r->source=nest_wake_key ? 2 : nest_timer_wake ? 1 : 3;
    r->key=nest_wake_key;
    r->alarm=nest_alarm_ms;
    r->slept=nest_slept_ms;
    dc_watch=r;
    dc_watch_end=resumed+2000000;
}
static void dc_log_flush(bool final){
    if(!dc_log || dc_logged==dc_dumped || !s_sd_ok || s_power_req || s_low_exit)return;
    if(!final && dc_logged-dc_dumped<128)return;
    FILE *f=fopen(dc_power_pen?"/sdcard/R121PLOG.CSV":"/sdcard/R121DLOG.CSV","a");
    if(!f)return;
    unsigned next=dc_dumped;
    if(fseek(f,0,SEEK_END)==0){
        if(ftell(f)==0)fputs("board,session_us,seq,total,start_ms,clock_s,pct,limit_ms,stop,minutes,span_ms,forecast_us,alarm_ms,sleep_ms,wake,key,rtc_us,repaid_ms,replay_us,left_us,screen_2s,sound_2s,skipped,points,restored_ms,margin_ms,save,checkpoint_us,resume_clock_s,sync_on,rtc_sample,rtc_diff_ms,adjust_ms,recoveries\n",f);
        static const char *const stops[]={"horizon","busy","memory","budget","step","screen","sound","link","handler","battery","save"};
        static const char *const wakes[]={"rejected","timer","key","other"};
        static const char *const saves[]={"none","saved","failed"};
        unsigned last=dc_logged-(!final && dc_watch!=NULL);
        if(dc_logged-next>DC_LOG_ROWS)next=dc_logged-DC_LOG_ROWS;
        for(;next<last;++next){
            const DcLogRow *r=&dc_log[next%DC_LOG_ROWS];
            if(fprintf(f,"%s,%lld,%u,%u,%u,%u,%d,%u,%s,%u,%u,%u,%u,%u,%s,%u,%u,%u,%u,%llu,%u,%u,%u,%u,%u,%u,%s,%u,%u,%d,%d,%d,%d,%u\n",
#if CONFIG_TAMANEST_BOARD_LCD154
                "LCD154",
#else
                "AMOLED216",
#endif
                (long long)mix_power.start,
                next+1,dc_logged,(unsigned)r->start,(unsigned)r->clock,r->pct,(unsigned)r->limit,
                stops[r->reason],r->minutes,(unsigned)r->span,(unsigned)r->forecast,
                (unsigned)r->alarm,(unsigned)r->slept,wakes[r->source],r->key,
                (unsigned)r->rtc,(unsigned)r->paid,(unsigned)r->replay,(unsigned long long)r->left,
                r->screen,r->sound,(unsigned)r->skipped,r->points,r->used*1800000u,
                (unsigned)r->margin,saves[r->saved],(unsigned)r->checkpoint,(unsigned)r->end_clock,
                r->sync_on,r->rtc_sample,(int)r->rtc_diff_ms,(int)r->adjust_ms,r->recoveries)<0)break;
        }
    }
    if(fclose(f)==0)dc_dumped=next;
}
static void dc_log_finish(void){dc_log_flush(true);}
