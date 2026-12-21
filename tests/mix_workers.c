/* Full worker alternative to the plain datagram simulator. */
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <assert.h>
#include "mix_air.h"
#define PORT(P) \
    void P##station_receive(const uint8_t *,unsigned); \
    void P##station_poll(unsigned,bool,unsigned); \
    bool P##mix_now_reply_pending(void); void P##station_check(unsigned); \
    void P##mix_now_tx(uint8_t); int P##mix_now_rx(uint8_t *);
PORT(side0_)
PORT(side1_)

typedef struct { unsigned at,n; uint8_t bytes[MIX_MTU]; } Frame;
static Frame air[2][96];
static unsigned now,after,period=1,wire=2,loss,dup,packets,missed;
void radio_start(void) {now=packets=missed=0;memset(air,0,sizeof air);}
void radio_config(unsigned step,unsigned after_ms)
{
    period=step;after=after_ms;
    if (getenv("MIX_WIRE")) wire=atoi(getenv("MIX_WIRE"));
    if (getenv("MIX_LOSS")) loss=atoi(getenv("MIX_LOSS"));
    if (getenv("MIX_DUP")) dup=atoi(getenv("MIX_DUP"));
    assert(wire<50 && period && period<=100);
}
static void enqueue(int i,const uint8_t *p,unsigned n,unsigned at)
{
    for (int j=0;j<96;j++) {
        Frame *f=&air[i][j];
        if (!f->n) { f->at=at; f->n=n; memcpy(f->bytes,p,n);return; }
    }
    assert(0);
}
int station_send(int i,const uint8_t *p,unsigned n)
{
    packets++;
    if (now<after || (loss && packets%loss==0)) {missed++;return 1;}
    enqueue(!i,p,n,now+wire);
    if (dup && packets%dup==0) enqueue(!i,p,n,now+wire+7);
    return 0;
}
void radio_begin_tick(void)
{
    now++;
    for (int i=0;i<2;i++) for (unsigned j=0;j<96;j++) {
        Frame *f=&air[i][j];
        if (f->n && f->at<=now) {
            (i ? side1_station_receive:side0_station_receive)(f->bytes,f->n);
            f->n=0;
        }
    }
}
bool radio_pending(int i) {return i ? side1_mix_now_reply_pending():side0_mix_now_reply_pending();}
void radio_poll(int i,bool uart) {(i ? side1_station_poll:side0_station_poll)(now,uart,period);}
void radio_send(int i,uint8_t b) {(i ? side1_mix_now_tx:side0_mix_now_tx)(b);}
int radio_receive(int i,uint8_t *b) {return (i ? side1_mix_now_rx:side0_mix_now_rx)(b);}
void radio_finish(void)
{
    side0_station_check(1);side1_station_check(1);
    fprintf(stderr,"ESP-NOW driver replay %u frames, dropped %u\n",packets,missed);
}
void radio_check_cancel(void)
{
    radio_start();
    for (unsigned s=1;s<=2;s++) {
        for (int ms=0;ms<900;ms++) {
            radio_begin_tick();
            radio_poll(0,ms<400);
            radio_poll(1,ms<400);
        }
        side0_station_check(s);side1_station_check(s);
    }
    puts("PASS worker cancel and reopen");
}
