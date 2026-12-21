/* Host tests for the same datagram parser, ACKs and queues used on device. */
#include <stdint.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "mix_air.h"

static MixAir a,b;
static uint8_t ram[2][2*NEST_IR_CAP],ma[6]={2,0,0,0,0,1},mb[6]={2,0,0,0,0,2};
static uint8_t packet[MIX_MTU],dest[6];

static unsigned next(MixAir *src,uint32_t ms)
{
    unsigned n=mix_air_output(src,dest,packet,ms);
    assert(n<=MIX_MTU);
    return n;
}
static void connect_pair(uint32_t ms,uint32_t tag)
{
    mix_air_init(&a,ram[0],tag);
    mix_air_init(&b,ram[1],tag+1);
    assert(next(&a,ms)==MIX_HEADER && dest[0]==255);
    mix_air_input(&b,ma,packet,MIX_HEADER,ms);
    assert(next(&b,ms)==MIX_HEADER && !memcmp(dest,ma,6));
    mix_air_input(&a,mb,packet,MIX_HEADER,ms);
    assert(next(&a,ms)==MIX_HEADER && !memcmp(dest,mb,6));
    mix_air_input(&b,ma,packet,MIX_HEADER,ms);
    assert(a.linked && b.linked);
}
static void check_backpressure(void)
{
    static uint8_t fill[NEST_IR_CAP];
    uint8_t value=0xc1;
    connect_pair(0,0x1234);
    assert(nest_ir_push(&b.rx,fill,sizeof fill));
    assert(nest_ir_push(&a.tx,&value,1) && next(&a,1)==MIX_HEADER+1);
    uint8_t prev[MIX_MTU];memcpy(prev,packet,MIX_HEADER+1);
    mix_air_input(&b,ma,packet,MIX_HEADER+1,1);
    assert(!b.received && next(&b,2)==MIX_HEADER);
    mix_air_input(&a,mb,packet,MIX_HEADER,2);
    assert(nest_ir_count(&a.tx)==1 && !mix_air_drained(&a));
    nest_ir_consume(&b.rx,sizeof fill);
    assert(!next(&a,18) && next(&a,19)==MIX_HEADER+1);
    mix_air_input(&b,ma,packet,MIX_HEADER+1,19);
    assert(next(&b,20)==MIX_HEADER); /* ACK intentionally lost */
    assert(next(&a,37)==MIX_HEADER+1);
    mix_air_input(&b,ma,packet,MIX_HEADER+1,37);
    assert(b.received==1 && b.duplicates==1 && next(&b,38)==MIX_HEADER);
    mix_air_input(&a,mb,packet,MIX_HEADER,38);
    assert(a.sent==1 && a.retries==2 && mix_air_drained(&a));
    assert(nest_ir_pop(&b.rx,&value) && value==0xc1 && !nest_ir_count(&b.rx));
    connect_pair(40,0x1235);
    mix_air_input(&b,ma,prev,MIX_HEADER+1,41); /* stale session */
    assert(next(&a,42)==0);
    assert(nest_ir_push(&a.tx,&value,1) && next(&a,43)==MIX_HEADER+1);
    mix_air_input(&b,mb,packet,MIX_HEADER+1,43); /* other MAC */
    mix_air_input(&b,ma,packet,MIX_HEADER,43);
    mix_air_input(&b,ma,packet,MIX_MTU+1,43);
    mix_air_input(&b,ma,NULL,0,43);
    packet[0]^=1;
    mix_air_input(&b,ma,packet,MIX_HEADER+1,43);
    assert(b.rejected==6 && !b.received && !nest_ir_count(&b.rx));
}
static uint8_t pattern(unsigned i,int j) {return (uint8_t)(31*i+5*(i>>10)+j);}
static void check_stream(void)
{
    enum { TOTAL=150000 };
    unsigned wrote[2]={0},read[2]={0},counter=0;
    uint32_t start=UINT32_MAX-123;
    connect_pair(start,0xaabbccdd);
    MixAir *p[2]={&a,&b};
    uint8_t *mac[2]={ma,mb};
    for (int j=0;j<2;j++) {
        /* Force 16-bit packet and 32-bit FIFO index wraps. */
        p[j]->next=UINT16_MAX-9;p[j]->received_seq=UINT16_MAX-10;
        p[j]->tx.head=p[j]->tx.tail=p[j]->rx.head=p[j]->rx.tail=UINT32_MAX-1900;
    }
    for (unsigned t=0;t<40000;t++) {
        for (int j=0;j<2;j++) {
            for (unsigned i=0;i<314 && wrote[j]<TOTAL;i++) {
                uint8_t byte=pattern(wrote[j],j);
                if (!nest_ir_push(&p[j]->tx,&byte,1)) break;
                wrote[j]++;
            }
            unsigned n=next(p[j],start+t);
            if (n && ++counter%9) {
                assert(!memcmp(dest,mac[!j],6));
                mix_air_input(p[!j],mac[j],packet,n,start+t);
                if (counter%17==0) mix_air_input(p[!j],mac[j],packet,n,start+t);
            }
            uint8_t byte;
            while (nest_ir_pop(&p[j]->rx,&byte)) {
                assert(byte==pattern(read[j],!j));read[j]++;
            }
        }
        if (read[0]==TOTAL && read[1]==TOTAL && mix_air_drained(&a) && mix_air_drained(&b)) break;
    }
    for (int j=0;j<2;j++)
        assert(wrote[j]==TOTAL && read[j]==TOTAL && p[j]->sent==TOTAL && p[j]->retries && p[j]->duplicates);
}
int main(void)
{
    check_backpressure();
    check_stream();
    puts("PASS stale sessions, wrong sender, bad lengths, backpressure, lost ACK, duplicate, wraps and 150000 bytes each way");
}
