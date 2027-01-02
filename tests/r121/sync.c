// SPDX-License-Identifier: GPL-3.0-or-later
// Host clock with a whole-second RTC and the real worker's correction FIFO.
#include <assert.h>
#include <stdio.h>
#include "dmc.h"
static bool s_clock_sync=true,good=true;
static int s_time_warp=1,s_btn_mask;
static int64_t guest;
static uint32_t rtc;
static unsigned sets;
static bool shared_time(uint32_t *t){*t=rtc;return good;}
uint32_t dmc_voice(const Dmc *d){(void)d;return 0;}
bool dmc_clock_sample(Dmc *d,int64_t *us){(void)d;*us=guest;return true;}
bool dmc_sync_clock(Dmc *d,uint32_t t){(void)d;(void)t;++sets;return true;}
#include "dmc_clock.h"
static int64_t board_us;
static int64_t sample(DcClock *c,int64_t at){
    rtc=(uint32_t)(board_us/1000000);
    return dc_clock_check(c,NULL,at,0,NULL);
}
static void exercise(int diff,int phase){
    DcClock c={0};
    guest=86398500000LL+phase*1000;
    board_us=guest+diff*1000000LL;
    assert(!sample(&c,1000000));
    assert(dc_clock_keys(&c,4,true)==(4|DMC_FOLLOW_CLOCK));
    guest+=1000000;board_us+=1000000;
    int64_t adj=sample(&c,2000000);
    assert(!dc_clock_accept(&c,adj,2000000,false));
    assert(!c.hold);
    int64_t lag=dc_clock_accept(&c,adj,2000000,true);
    if(diff>0){
        assert(lag>0 && !c.hold);
        NestMinute n={0};
        nest_minute_begin(&n,lag,2000000,1);
        int edges=0;
        while(n.left){
            int64_t prev=guest;
            guest+=nest_minute_take(&n,true,5000);
            if(guest/60000000!=prev/60000000){
                ++edges;
                int64_t pending=n.left;
                assert(!nest_minute_take(&n,false,5000));
                assert(pending==n.left);
            }
        }
        assert(edges==(guest/60000000)-(86399500000LL+phase*1000)/60000000);
    }else{
        assert(!lag && c.hold>0);
        assert(dc_clock_hold(&c,12345,false)==12345);
        while(c.hold){
            guest+=dc_clock_hold(&c,500000,true);
            board_us+=500000;
        }
    }
    assert(board_us-guest>=-500000 && board_us-guest<=500000);
    assert(!sets && c.recovered==1);
}
int main(void){
    int n=0;
    for(int i=-120;i<=120;i++)if(i<-1||i>1){
        for(int p=-500;p<500;p+=20){exercise(i,p);++n;}
    }
    DcClock c={0};
    guest=26700500000LL;board_us=guest+60000000;
    assert(!sample(&c,0));
    board_us=guest;
    assert(!sample(&c,1000000) && !c.suspect && !sets);
    s_clock_sync=false;
    assert(dc_clock_keys(&c,3,true)==3);
    s_clock_sync=true;good=false;
    assert(!sample(&c,18000000) && !c.locked && c.failures==1);
    good=true;
    board_us+=3600000000LL;
    assert(!sample(&c,20000000) && !sets && !c.suspect);
    c=(DcClock){0};guest=86300500000LL;
    rtc=500;
    NestMinute nap={.left=540000000};
    assert(!dc_clock_check(&c,NULL,541000000,0,&nap));
    assert(nap.left==540000000 && c.suspect==60000000);
    guest+=nap.left;board_us=guest+60000000;
    assert(sample(&c,542000000)==60000000 && !sets);
    printf("%d confirmed clock corrections, foreground events, false readings and wake recovery OK\n",n);
}
