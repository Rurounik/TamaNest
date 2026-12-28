#ifndef TN_CLASSIC_DPOWER_INPUT_H
#define TN_CLASSIC_DPOWER_INPUT_H
#include <stdint.h>
#include <stdbool.h>
/* DP key masks are independent from DT's CD0 burst and Wave bits. */
enum {DP_LEFT=1,DP_DOWN=2,DP_RIGHT=4,DP_UP=8,DP_CARD=16,DP_STEP=32};
static inline uint8_t dp_touch_mask(int x,int y){
    if(x<0||y<0||x>=240||y>=240)return 0;
    if(y<64)return DP_UP;
    if(y>=176)return DP_DOWN;
    if(x<80)return DP_LEFT;
    if(x>=160)return DP_RIGHT;
    return 0; /* centre taps never slash */
}
typedef struct {int64_t since,right_until;bool c_held;} dp_phys_state;
static inline uint8_t dp_physical_tick(dp_phys_state *p,uint8_t raw,int64_t now){
    if(raw&4){if(!p->c_held){p->since=now;p->c_held=true;}p->right_until=0;}
    else if(p->c_held){if(now-p->since<1800000)p->right_until=now+110000;p->c_held=false;}
    return (uint8_t)((raw&3)|((now<p->right_until)?DP_RIGHT:0));
}
/* EU101 CD2 is normally low. A physical card raises it then lowers it.
 * Recognise a complete downward swipe before queuing its measured time;
 * replay that duration in guest time (no fixed 160-ms pulse). */
enum {DP_CARD_IDLE=0,DP_CARD_WAIT=1,DP_CARD_MEASURE=2};
#define DP_SWIPE_TOP 64
#define DP_SWIPE_BOTTOM 192
#define DP_SWIPE_MIN_US 20000LL
#define DP_SWIPE_MAX_US 2000000LL
typedef struct {uint32_t epoch;int64_t prev_us,top_us;int prev_y,max_y;bool down,armed,crossed,blocked;} dp_swipe_state;
static inline int64_t dp_cross_time(int prev_y,int y,int64_t prev_us,int64_t now,int line){
    return prev_us+(now-prev_us)*(line-prev_y)/(y-prev_y);
}
/* A contact already present when the ROM opens the reader is not a card.
 * A new contact must start above the upper line; no upward or partial swipe. */
static inline uint32_t dp_swipe_tick(dp_swipe_state *s,uint32_t epoch,bool down,int x,int y,int64_t now){
    if(epoch!=s->epoch){s->epoch=epoch;s->armed=false;s->crossed=false;s->blocked=s->down||down;}
    if(!down){s->down=false;s->armed=false;s->crossed=false;s->blocked=false;return 0;}
    if(!s->down){s->down=true;s->armed=epoch&&!s->blocked&&x>=0&&x<240&&y>=0&&y<DP_SWIPE_TOP;s->crossed=false;s->max_y=y;s->prev_y=y;s->prev_us=now;return 0;}
    if(!s->armed)return 0;
    if(x<0||x>=240||y<0||y>=240||now<=s->prev_us||now-s->prev_us>100000||y<s->max_y-24){s->armed=false;return 0;}
    if(y>s->max_y)s->max_y=y;
    if(!s->crossed&&s->prev_y<DP_SWIPE_TOP&&y>=DP_SWIPE_TOP){s->top_us=dp_cross_time(s->prev_y,y,s->prev_us,now,DP_SWIPE_TOP);s->crossed=true;}
    uint32_t duration=0;
    if(s->crossed){
        if(now-s->top_us>DP_SWIPE_MAX_US+100000){s->armed=false;return 0;}
        if(s->prev_y<DP_SWIPE_BOTTOM&&y>=DP_SWIPE_BOTTOM){int64_t elapsed=dp_cross_time(s->prev_y,y,s->prev_us,now,DP_SWIPE_BOTTOM)-s->top_us;
            if(elapsed>=DP_SWIPE_MIN_US&&elapsed<=DP_SWIPE_MAX_US)duration=(uint32_t)elapsed;
            s->armed=false; /* one card per contact */
        }
    }
    s->prev_y=y;s->prev_us=now;return duration;
}
typedef struct {uint64_t card_until,step_due;unsigned step_phase;} dp_input_state;
static inline bool dp_step_idle(const dp_input_state *p){return !p->step_phase;}
static inline uint8_t dp_card_tick(dp_input_state *p,uint64_t cyc,unsigned phase,uint32_t duration,bool paused){
    if(paused||phase==DP_CARD_IDLE)p->card_until=0;
    else if(cyc>=p->card_until&&phase==DP_CARD_WAIT&&duration>=DP_SWIPE_MIN_US&&duration<=DP_SWIPE_MAX_US)p->card_until=cyc+(uint64_t)duration*4u;
    return cyc<p->card_until?DP_CARD:0;
}
static inline uint8_t dp_input_tick(dp_input_state *p,uint64_t cyc,uint8_t k,bool paused,bool start_step){
    if(p->step_phase&&cyc>=p->step_due){p->step_phase--;p->step_due=cyc+200000u;}
    if(!p->step_phase&&start_step&&!paused){p->step_phase=2;p->step_due=cyc+200000u;}
    // Finish any in-flight step even if the quick menu opens; no new steps while paused.
    return (uint8_t)((paused?0:(k&31u))|(p->step_phase==2?DP_STEP:0));
}
/* Panel policy only. Guest CPU, timers, motion and saves are not paused. */
typedef struct {int64_t home_since,last_activity;bool tracking;} dp_sleep_state;
static inline bool dp_panel_should_sleep(dp_sleep_state *p,int64_t now,bool lcd,bool home,bool active){
    if(!p->tracking&&!home)p->home_since=now;
    if(!home){p->tracking=false;p->last_activity=now;}
    else if(!p->tracking){p->tracking=true;p->home_since=now;p->last_activity=now;}
    if(active)p->last_activity=now;
    if(!lcd)return true;
    return home&&!active&&now-p->home_since>=15000000LL&&now-p->last_activity>=15000000LL;
}
#endif
