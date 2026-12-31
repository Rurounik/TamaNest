// SPDX-License-Identifier: GPL-3.0-or-later
// Real UI, transport, records and acknowledgements, simulated cartridge.
// The separate, offline cartridge target exercises the actual NFC guest.
#include "u4_link.h"
static const char *const four_pairs[]={"xr","rx","gr","pp","am","xx","dd"};
static char u4_offer;
static bool u4_request, four_complete;
static char tn4u_online_offer(Emu *e){assert(e->dev.nfc_pn512);return u4_offer;}
static void tn4u_dress_follow(bool listen){
    if(scenario==31)assert(listen==(role=='J') && u4_dress.mode==(listen?'l':'s'));
    else assert(!listen && !u4_dress.mode);
}
void tc_dep_end(bool ok){four_complete=ok;}
static bool tn4u_online_idle(Emu *e){return true;}
static int test_listen(Emu *e,unsigned *n,bool (*idle)(Emu *)){
    assert(role=='J' && (scenario==28 || scenario>=30));
    return U4_DONE;
}
static bool test_start(U4Link *u,Emu *e,char m,uint8_t activity){
    static const unsigned expected[]={5,5,2,7,6,5,3};
    assert(activity==expected[scenario-25]);
    u->role=u4_role(m);
    assert((u->role==1)==((role=='H')!=(scenario==26)));
    u->started=true;u->activity=activity;u->e=e;
    return true;
}
static int test_step(U4Link *u){
    if(u->turn==u4_count(u)){u->closed=true;return U4_DONE;}
    unsigned t=u->turn;
    bool out=((t&1)==0)==(u->role==1);
    if(!out && !u->size)return U4_READ;
    unsigned n=u->activity==2?364:t==2?7306:t==3?11026:262;
    unsigned op[]={0,0,0xa0,0x20,0x22,0x24,0x28,0x26};
    uint8_t fill=(uint8_t)(t+31*u->activity);
    if(out){
        uint32_t body=n-4;
        memset(u->data,fill,n);
        memcpy(u->data,&body,4);memcpy(u->data+76,&body,4);
        memcpy(u->data+4,"TAMAGO",6);
        u->data[80]=u->activity;
        u->data[98]=(t==2 || t==3 || u->activity==2?op[u->activity]:t<2?0:0x90)+(t&1);
        u->size=n;
    }else{
        assert(u->size==n);
        for(unsigned i=100;i<n;i++)assert(u->data[i]==fill);
    }
    assert(u4_record(u));
    if(!out)u->size=0;
    u->turn++;
    return out?U4_WRITE:U4_MORE;
}
#define u4_listen test_listen
#define u4_start test_start
#define u4_step test_step
