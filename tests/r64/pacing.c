// SPDX-License-Identifier: GPL-3.0-or-later
#include "t18_pacing.h"
#include <assert.h>
#include <stdio.h>

int main(void){
    for(unsigned hz=30;hz<=120;hz+=10){
        int64_t held=0, balance=1000000/hz;
        assert(!t18_pace_frame(&held,&balance,0,hz,true,false,1));
        balance=250000;
        assert(!t18_pace_frame(&held,&balance,0,hz,true,true,1));
        assert(!t18_pace_frame(&held,&balance,0,hz,false,false,1));
        assert(!t18_pace_frame(&held,&balance,0,hz,true,false,2));
        assert(balance==250000 && held==0);
        assert(t18_pace_frame(&held,&balance,50000,hz,true,false,1));
        assert(held==300000 && balance==0);
        /* Seven more frames 100 ms apart at X1, despite a 300 ms stall. */
        for(int i=1;i<=700;i++){
            balance+=1000;
            assert(!t18_pace_sleep(&held,balance,false,false));
            assert(balance==1000);
            balance-=1000;
            if(i%100==0)assert(!t18_pace_frame(&held,&balance,0,hz,true,false,1));
        }
        assert(!t18_pace_sleep(&held,0,true,true));
        assert(!t18_pace_sleep(&held,500000,true,false));
        int64_t settled=0;
        while(held){
            int64_t paid=t18_pace_sleep(&held,1000,true,false);
            assert(paid>0 && paid<=9000);
            settled+=paid;
        }
        assert(settled==300000);
    }
    puts("Visible pacing, radio, speed override and sleep settlement OK");
}
