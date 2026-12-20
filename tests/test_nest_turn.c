#include <assert.h>
#include <stdio.h>
#include "t18_peer_turn.h"
#define HZ 96000000u
static void frame(tn_turn *t,unsigned addr,unsigned ctrl){
    tn_turn_tx(t,0xc0);tn_turn_tx(t,addr);tn_turn_tx(t,ctrl);
    tn_turn_tx(t,0x7d);tn_turn_tx(t,0xe1); /* escaped delimiter */
    tn_turn_tx(t,1);tn_turn_tx(t,2);tn_turn_tx(t,0xc1);
}
int main(void){
    tn_turn t={0};
    frame(&t,255,0x3f);assert(!t.arm);
    frame(&t,4,0x73);assert(!t.arm);
    frame(&t,5,0x53);assert(!t.arm);
    frame(&t,5,0x31);assert(!t.arm);
    frame(&t,5,0x34);assert(t.arm);
    assert(!tn_turn_wait(&t,false,0,HZ,0));
    unsigned guest=0;
    for(unsigned w=2;w<=720;w+=2){
        guest+=t.paused?0:2;
        tn_turn_wait(&t,w==720,guest*96000ULL,HZ,w*1000LL);
    }
    assert(guest==160&&!t.waiting&&!t.paused&&!t.expired);
    frame(&t,4,0x30);assert(t.arm);
    assert(!tn_turn_wait(&t,false,HZ,HZ,1000000));
    assert(tn_turn_wait(&t,false,HZ*2,HZ,8999999));
    assert(!tn_turn_wait(&t,false,HZ*2,HZ,9000000));
    assert(t.expired==1&&!t.waiting);
    assert(!tn_turn_wait(&t,false,HZ*3,HZ,9000001)&&t.expired==1);
    frame(&t,5,0x34);assert(!tn_turn_wait(&t,true,0,HZ,1));
    assert(!tn_turn_wait(&t,false,HZ,HZ,20000));
    frame(&t,4,0x10);tn_turn_wait(&t,false,HZ,HZ,1);
    assert(!tn_turn_wait(&t,false,0,HZ,2)&&!t.waiting);
    puts("PASS native data window, 720 ms reply, bounded lost peer, fast reply, disconnect, reset");
    return 0;
}
