#ifndef MIX_ACTIVE
#define MIX_ACTIVE false
#endif
/* Simulated ESP-NOW channel shared between independent ON/Meets cores.
 * The actual firmware polls the radios. Only run the worker tasks here. */
#include "mix_air.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define PORT(P) \
 void P##station_receive(const uint8_t *,unsigned); \
 void P##station_poll(unsigned,bool,unsigned); \
 unsigned P##station_starts(void); void P##station_quiet(void); \
 unsigned P##phone_count(void); bool P##t18link_on(void);bool P##t18ble_on(void); \
 void P##peer_release(void); bool P##peer_home(void);
PORT(a_)
PORT(b_)
typedef struct { unsigned at,n; uint8_t bytes[MIX_MTU]; } Frame;
static Frame channel[2][96];
static unsigned now,wire=2,loss,dup_rate,packets,missed,delay,first;
static void radio_start(void) {
    if (getenv("NEST_WIRE")) wire=atoi(getenv("NEST_WIRE"));
    if (getenv("NEST_LOSS")) loss=atoi(getenv("NEST_LOSS"));
    if (getenv("NEST_DUP")) dup_rate=atoi(getenv("NEST_DUP"));
    if (getenv("NEST_DELAY")) delay=atoi(getenv("NEST_DELAY"));
    assert(wire<50);
}
static void enqueue(int i,const uint8_t*p,unsigned n,unsigned at) {
    for (int j=0;j<96;j++) {
        Frame *f=&channel[i][j];
        if (!f->n) {f->at=at; f->n=n; memcpy(f->bytes,p,n);return;}
    }
    assert(0);
}
int station_send(int i,const uint8_t*p,unsigned n) {
    if (getenv("NEST_TRACE") && n>MIX_HEADER) {
        static unsigned len[2];
        static uint8_t hdr[2][10];
        for (unsigned j=MIX_HEADER;j<n;j++) {
            if(p[j]==0xc0) len[i]=0;
            if(len[i]<10) hdr[i][len[i]]=p[j];
            len[i]++;
            if(p[j]==0xc1) {
                printf("F %u %d len %u ",now,i,len[i]);
                for(unsigned k=1;k<10 && k<len[i];k++) printf("%02x",hdr[i][k]);
                puts("");
            }
        }
    }
    if (!first) first=now;
    packets++;
    if (now-first<delay || (loss && packets%loss==0)) {missed++;return 1;}
    enqueue(!i,p,n,now+wire);
    if (dup_rate && packets%dup_rate==0) enqueue(!i,p,n,now+wire+7);
    return 0;
}
static void radio_begin_tick(void) {
    now++;
    if (packets)
        for (int i=0;i<2;i++) for (unsigned j=0;j<96;j++) {
            Frame *f=&channel[i][j];
            if (f->n && f->at<=now) {
                (i ? b_station_receive:a_station_receive)(f->bytes,f->n);
                f->n=0;
            }
        }
    a_station_poll(now,false,1);
    b_station_poll(now,MIX_ACTIVE,1);
}
static void radio_finish(void) {
    a_station_quiet();b_station_quiet();
    printf("ESP-NOW A %u B %u frames %u drops %u BLE A %u B %u\n",a_station_starts(),b_station_starts(),packets,missed,a_phone_count(),b_phone_count());
}
