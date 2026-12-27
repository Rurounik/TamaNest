// SPDX-License-Identifier: GPL-3.0-or-later
#include "nest_audio_clock.h"
#include <assert.h>
#include <stdio.h>
#define MS 1000000ULL
static unsigned simulate(unsigned paced,unsigned supply,unsigned blocks){
    uint64_t lead=32*MS;
    unsigned empty=0;
    for(unsigned i=0;i<blocks;i++){
        lead+=MS*supply;
        uint64_t use=paced?nest_audio_advance(lead,8*MS):(lead>=8*MS?8*MS:0);
        assert(use<=lead&&use<=8*MS);
        if(!use)empty++;
        lead-=use;
    }
    return empty;
}
int main(void){
    for(uint64_t t=0;t<50*MS;t+=125000){
        uint64_t use=nest_audio_advance(t,8*MS);
        assert(!use||(use>=6*MS&&use<=8*MS&&use<=t));
        if(t>=24*MS)assert(use==8*MS);
    }
    assert(!simulate(1,8,10000));
    assert(simulate(1,0,100)>90);
    unsigned before=simulate(0,7,64),after=simulate(1,7,64);
    assert(before>0&&after==0);
    printf("Audio queue: %u -> %u empty writes in 64 blocks at 7/8 supply\n",before,after);
}
