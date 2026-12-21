/* Two independent copies of the firmware transport. Replace the physical
 * ESP-NOW channel with a clocked queue, carrying full datagrams and MACs. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "mix_air.h"
static uint8_t mac[2][6]={{2,3,4,5,6,1},{2,3,4,5,6,2}};
static uint8_t memory[2][2*NEST_IR_CAP];
static MixAir ends[2];
static unsigned now,period=1,wire=2,after,loss,dup,packets,missed,opens[2],closed[2],stopped[2];
static bool on[2];
typedef struct { unsigned at,n; uint8_t bytes[MIX_MTU]; } Frame;
static Frame air[2][64];

void radio_start(void)
{
    memset(ends,0,sizeof ends);
    memset(air,0,sizeof air);
    memset(on,0,sizeof on);
    memset(opens,0,sizeof opens);
    memset(stopped,0,sizeof stopped);
    memset(closed,0,sizeof closed);
    now=packets=missed=0;
}
void radio_config(unsigned tick,unsigned after_ms)
{
    period=tick; after=after_ms;
    wire=getenv("MIX_WIRE")?(unsigned)atoi(getenv("MIX_WIRE")):2;
    loss=getenv("MIX_LOSS")?(unsigned)atoi(getenv("MIX_LOSS")):0;
    dup=getenv("MIX_DUP")?(unsigned)atoi(getenv("MIX_DUP")):0;
    assert(wire<50 && period && period<=100);
}
static void queue(int i,const uint8_t *p,unsigned n,unsigned at)
{
    for (unsigned j=0;j<64;j++) {
        Frame *f=&air[i][j];
        if (!f->n) { f->at=at; f->n=n; memcpy(f->bytes,p,n);return; }
    }
    assert(0);
}
void radio_begin_tick(void)
{
    now++;
    for (int i=0;i<2;i++) for (int j=0;j<64;j++) {
        Frame *f=&air[i][j];
        if (f->n && f->at<=now) {
            if (on[!i]) mix_air_input(&ends[!i],mac[i],f->bytes,f->n,now);
            f->n=0;
        }
    }
}
/* No driver pacing in the isolated packet test. */
bool radio_pending(int i) {(void)i;return false;}
void radio_poll(int i,bool uart)
{
    MixAir *a=&ends[i];
    if (uart && !on[i]) {
        opens[i]++;
        mix_air_init(a,memory[i],(unsigned)(967+i*219+opens[i]));
        on[i]=true;stopped[i]=0;
    }
    if (!on[i]) return;
    if (!uart && !stopped[i]) stopped[i]=now;
    if (stopped[i] && now-stopped[i]>=250) {
        assert(mix_air_drained(a));
        on[i]=false;closed[i]++;return;
    }
    if (now%period) return;
    uint8_t dst[6],p[MIX_MTU];
    unsigned n=mix_air_output(a,dst,p,now);
    if (!n) return;
    assert(n<=MIX_MTU && (p[4]==1 ? dst[0]==255 && n==MIX_HEADER : !memcmp(dst,mac[!i],6)));
    packets++;
    if (now<after || (loss && packets%loss==0)) {missed++;return;}
    queue(i,p,n,now+wire);
    if (dup && packets%dup==0) queue(i,p,n,now+wire+7);
}
void radio_send(int i,uint8_t b)
{
    assert(on[i] && nest_ir_push(&ends[i].tx,&b,1));
}
int radio_receive(int i,uint8_t *b)
{
    return on[i] && nest_ir_pop(&ends[i].rx,b);
}
void radio_finish(void)
{
    for (int i=0;i<2;i++) {
        assert(!on[i] && opens[i]==1 && closed[i]==1 && ends[i].linked);
        assert(ends[i].sent==ends[!i].received);
        assert(!nest_ir_count(&ends[i].rx));
    }
    fprintf(stderr,"ESP-NOW frames %u, dropped %u, retries %u, duplicates %u\n",
        packets,missed,ends[0].retries+ends[1].retries,ends[0].duplicates+ends[1].duplicates);
}
void radio_check_cancel(void)
{
    radio_start();radio_config(1,0);
    for (int session=1;session<=2;session++) {
        for(int ms=0;ms<450;ms++) {
            radio_begin_tick();
            for(int i=0;i<2;i++) radio_poll(i,ms<170);
        }
        for(int i=0;i<2;i++) assert(!on[i] && closed[i]==(unsigned)session && ends[i].linked);
    }
    puts("PASS cancel and reopen");
}
