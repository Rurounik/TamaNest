// SPDX-License-Identifier: GPL-3.0-or-later
// Optional private test. No ROMs, saves or identifiers on the socket.
// Arguments: ROM, matching internal ROM and a private battle-wait snapshot.
#include "dmc_online.h"
#include <cstdio>
#include <cstdlib>
#include <cassert>
#include <cstring>
int main(int argc,char **argv){
    assert(argc==4);
    auto f=fopen(argv[1],"rb");
    assert(f);
    unsigned fp=2166136261u;
    for(int i=0;i<65536;i++){int c=getc(f);assert(c>=0);fp=(fp^c)*16777619u;}
    fclose(f);
    Dmc *d=nullptr;
    assert(dmc_open(&d,argv[1],argv[2],fp,malloc,free)==DMC_OK);
    assert(dmc_resume(d,argv[3])==DMC_OK);
    auto port=dmc_pins(d);
    assert(dc_net_port(port) && dmc_online_checkpoint(d,false));
    DcBattle battle={d,port.service,0,false,false,false};
    char input[64],output[34];
    setbuf(stdout,nullptr);
    printf("%c\n",port.service);
    while(fgets(input,sizeof input,stdin)){
        if(input[0]=='X')break;
        int n=dc_net_step(&battle,input,strcspn(input,"\r\n"),output);
        if(n<0)break;
        if(battle.done) {
            assert(battle.turn==4 && !dmc_pins(d).service);
            for(int j=0;j<12000;j++)assert(dmc_step(d,2000,0));
            puts("done");
            dmc_close(d);
            return 0;
        }
        output[n]=0;
        puts(output);
    }
    assert(dmc_online_checkpoint(d,true) && dc_net_port(dmc_pins(d)));
    puts("restored");
    dmc_close(d);
    return 2;
}
