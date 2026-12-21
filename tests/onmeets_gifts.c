/* Host-only driver for the R26 tests. The guest decides the outcome.
 * All snapshots are created inside the runner's temporary directory. */
#define main pair_original_main
#include "onmeets_pair.c"
#undef main

#define SAVE_API(p) bool p##t18g_snapshot(void); bool p##t18g_write_snapshot(const char *); \
    bool p##t18g_load(const char *); int p##t18g_param_rd(uint32_t,int); uint32_t p##t18g_cow_fails(void);
SAVE_API(a_)
SAVE_API(b_)
static void stage(int n) {
    assert(a_t18g_param_rd(0x52,1)==n && b_t18g_param_rd(0x52,1)==n);
}
static void save_pair(void) {
    assert(!a_t18g_cow_fails() && !b_t18g_cow_fails());
    assert(a_t18g_snapshot() && a_t18g_write_snapshot("a.sav"));
    assert(b_t18g_snapshot() && b_t18g_write_snapshot("b.sav"));
}
static void begin_games(void) {
    rest(14000);both(2,1);both(1,10);both(2,4);rest(1500);
    key(0,1);both(2,2);rest(1000);key(0,1);both(2,9);rest(4000);
    both(2,18);rest(5000);both(2,6);rest(104000);both(2,1);rest(3000);
    both(2,1);rest(5000);both(2,1);rest(25000);both(2,1);rest(4000);
    both(2,1);rest(2000);
    stage(1);
    assert(a_peer_home() && b_peer_home());
}
static void compare_wire(void) {
    unsigned an, bn, ar, br;
    const unsigned char *atx=a_peer_bytes(true,&an), *btx=b_peer_bytes(true,&bn);
    const unsigned char *arx=a_peer_bytes(false,&ar), *brx=b_peer_bytes(false,&br);
    assert(an && bn && an==br && bn==ar);
    assert(!memcmp(atx,brx,an) && !memcmp(btx,arx,bn));
    printf("UART A=%u B=%u byte-for-byte OK\n",an,bn);
    assert(!a_phone_count() && !b_phone_count());
    assert(a_station_starts()==1 && b_station_starts()==1);
    assert(an>40000 && bn>40000);
}
static void transfer(bool reverse,bool other) {
    entry();
    const char *send="BABBBAABB", *receive="BABA....B";
    actions(reverse?receive:send,reverse?send:receive);
    actions(other?".":"B",other?"B":".");
    rest(69400);
    compare_wire();
    /* Some guests show dialogue after the delivery animation. */
    for (int n=0;n<8 && (!a_peer_home() || !b_peer_home());n++) {
        snapshot();
        key(a_peer_home()?0:2,b_peer_home()?0:2);
        rest(1500);
    }
    snapshot();
    assert(a_peer_home() && b_peer_home());
    stage(2);
    save_pair();
}
static void gift(const char *cmd) {
    bool vr=strstr(cmd,"-vr")!=NULL,other=strstr(cmd,"-other")!=NULL;
    begin_games();
    a_peer_prepare(2);b_peer_prepare(2);
    int cost=a_peer_pts();
    /* The number of shopkeeper dialogue pages depends on the game. */
    int pages = strstr(cmd,"-on") ? 11 : a_t18g_wonder() ? 10 : 8;
    char path[48];
    snprintf(path,sizeof path,"AAAAAA%.*sAB%sBAB.......C.....",pages,"BBBBBBBBBBB",vr?"A":"");
    actions(path,".........................B");
    assert(cost-a_peer_pts()==(vr?800:200));
    assert(a_peer_home() && b_peer_home());
    transfer(false,other);
}
static void inventory(void) {
    stage(2);
    assert(a_peer_home() && b_peer_home());
    both(1,8);both(2,2);snapshot();
    for (int i=0;i<3;i++) {both(1,1);snapshot();}
    puts("Reopened both item boxes in a fresh process.");
}
static void wedding(bool second) {
    stage(4); entry(); actions("BAAB","BAAB");
    actions(second?".":"B",second?"B":".");
    for(int j=0;j<(second?74:82);j++){rest(2000);snapshot();}
    if(!second)rest(1000);
    compare_wire();
    stage(1);
    if(second) {
        both(2,47);rest(15400);
    } else {
        /* Two babies. The games require two different names. */
        for(int i=0;i<14;i++){key(2,2);rest(750);}
        both(2,32);
        for(int i=0;i<7;i++)key(0,2);
        rest(20250);both(2,10);rest(13000);
        both(1,1);both(2,1);both(1,1);both(2,5);rest(22000);
    }
    assert(a_peer_home() && b_peer_home());
    stage(1);save_pair();snapshot();
}
int main(int argc,char**argv) {
    assert(argc==4);
    const char *cmd=argv[3];
    setbuf(stdout,NULL);
    radio_start(); a_peer_open(argv[1]);b_peer_open(argv[2]);
    if(!strcmp(cmd,"seed")) {
        begin_games();save_pair();
    } else if(!strncmp(cmd,"gift",4)) {
        gift(cmd);
    } else {
        assert(a_t18g_load("a.sav") && b_t18g_load("b.sav"));rest(800);
        if(!strcmp(cmd,"return")){
            stage(2);
            assert(a_peer_home() && b_peer_home());
            transfer(true,true);
        } else if(!strcmp(cmd,"inventory")){
            inventory();
        } else if(!strcmp(cmd,"adult")){
            stage(1);a_peer_prepare(4);b_peer_prepare(4);stage(4);
            rest(24000);save_pair();
            wedding(false);
        } else if(!strcmp(cmd,"prepare")){
            stage(1);a_peer_prepare(4);b_peer_prepare(4);stage(4);
            rest(24000);save_pair();
        } else if(!strcmp(cmd,"wedding")) {
            wedding(true);
        } else if(!strcmp(cmd,"reload")) {
            assert(a_peer_home() && b_peer_home());stage(1);
            both(1,1);both(2,2);snapshot();actions("A","A");
            puts("Loaded the two profiles in a fresh process.");
        } else return 2;
    }
    assert(!a_t18g_cow_fails() && !b_t18g_cow_fails());
    radio_finish();a_peer_release();b_peer_release();
    a_t18g_close();b_t18g_close();
    return 0;
}
