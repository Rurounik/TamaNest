// SPDX-License-Identifier: GPL-3.0-or-later
// Private inputs in groups of three: cartridge, mask, battle-wait snapshot.
// Run one service per invocation. Each ordered pair gets two independent CPUs.
#include "dmc_online.h"
#include <cstdio>
#include <cstdlib>
#include <cassert>
#include <vector>

static Dmc *load(char **args){
    FILE *f=fopen(args[0],"rb");
    assert(f);
    unsigned fp=2166136261u;
    for(int i=0;i<65536;i++){int c=getc(f);assert(c>=0);fp=(fp^c)*16777619u;}
    fclose(f);
    Dmc *d=nullptr;
    assert(dmc_open(&d,args[0],args[1],fp,malloc,free)==DMC_OK);
    assert(dmc_resume(d,args[2])==DMC_OK);
    assert(dc_net_port(dmc_pins(d)) && dmc_online_checkpoint(d,false));
    return d;
}
static void restore(Dmc *d){
    assert(dmc_online_checkpoint(d,true));
    assert(dc_net_port(dmc_pins(d)));
}
static void pair(Dmc *host,Dmc *guest,int extra){
    restore(host);
    restore(guest);
    uint8_t mode=dmc_pins(host).service;
    assert(mode==dmc_pins(guest).service);
    DcBattle a={host,mode,0,false,false,false},b={guest,mode,0,false,false,false};
    char u[34],v[34];
    assert(dc_net_step(&b,"W",1,v)==0);
    assert(dc_net_step(&a,"S",1,u)==33);
    for(int i=0;i<4;i++){
        int n=i%2?dc_net_step(&a,v,33,u):dc_net_step(&b,u,33,v);
        assert(n==(i<3?33:1));
    }
    assert(*u=='A');
    for(auto p:{&a,&b}){
        assert(p->turn==4 && dc_net_step(p,"K",1,u)==0 && p->done);
        assert(!dmc_pins(p->guest).service);
        for(int i=0;i<extra;i+=2)assert(dmc_step(p->guest,2000,0));
    }
}
int main(int argc,char **argv){
    assert(argc>=4 && (argc-1)%3==0);
    int extra=getenv("POST_MS")?atoi(getenv("POST_MS")):500;
    std::vector<Dmc *> tx,rx;
    for(int i=1;i<argc;i+=3){
        tx.push_back(load(argv+i));
        rx.push_back(load(argv+i));
    }
    int count=0;
    for(unsigned i=0;i<tx.size();i++){
        for(unsigned j=0;j<rx.size();j++){
            fprintf(stderr,"case %u -> %u\n",i,j);
            pair(tx[i],rx[j],extra);
            count++;
        }
        restore(tx[i]);
        // Drop a connection partway through. Rewind and replay with the same station.
        DcBattle b={tx[i],dmc_pins(tx[i]).service,0,false,false,false};
        char f[34];
        assert(dc_net_step(&b,"S",1,f)==33);
        assert(dc_net_step(&b,"X",1,f)==-1);
        pair(tx[i],rx[i],extra);
    }
    for(auto d:tx)dmc_close(d);
    for(auto d:rx)dmc_close(d);
    printf("%d ordered pairs, %zu cancel and replay, %d ms post-link per guest passed\n",count,tx.size(),extra);
}
