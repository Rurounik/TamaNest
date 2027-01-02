// SPDX-License-Identifier: GPL-3.0-or-later
// Simulate a board RTC ahead and behind after parking across midnight.
#include <assert.h>
#include <stdio.h>
#include "dmc.h"
static bool s_clock_sync=true;
static int s_time_warp=1,s_btn_mask;
static uint32_t board_at,edits;
static int64_t guest;
static bool shared_time(uint32_t *t){*t=board_at;return true;}
uint32_t dmc_voice(const Dmc *d){(void)d;return 0;}
bool dmc_clock_sample(Dmc *d,int64_t *us){(void)d;*us=guest;return true;}
bool dmc_sync_clock(Dmc *d,uint32_t target){(void)d;assert(target==board_at);++edits;return true;}
#include "dmc_clock.h"
int main(void){
    int tested=0;
    for(int h=1;h<=12;h++){
        for(int offset=-120;offset<=120;offset++){
            DcClock c={0};
            int64_t span=3600000000LL*h;
            NestMinute nap={.left=span};
            guest=72000500000LL;
            board_at=(72000+3600*h+offset)%86400;
            dc_clock_check(&c,NULL,0,0,&nap);
            assert(nap.left==span+offset*1000000LL && !edits);
            tested++;
        }
    }
    DcClock c={0};
    guest=42000000;board_at=167;
    dc_clock_check(&c,NULL,0,0,NULL);
    assert(!edits); // no skip from an unsolicited sample
    c.anchor=true;
    dc_clock_check(&c,NULL,16000000,0,NULL);
    assert(edits==1); // explicit clock sync remains possible
    printf("%d RTC drift cases passed, plus normal and explicit anchors\n",tested);
}
