// SPDX-License-Identifier: GPL-3.0-or-later
/* Link regression. Use an owned EN cartridge and two independent CPUs.
 * cc -std=c17 -O3 -Imain -DTGZ_TEST_LINK tests/tamagezi.c main/tamagezi.c main/mix_air.c -o pair
 * ./pair path/to/tamagezi_en.bin
 *
 * Only replace radio delivery. Run the production discovery, sequencing,
 * retries, virtual pins, interrupts and both copies of the game code. */
#include "tamagezi_link.h"
#include "mix_air.h"

typedef struct {
    MixAir air;
    TgzWire wire;
    uint8_t storage[2*NEST_IR_CAP];
    unsigned open_at,close_at,opens,frames;
    bool live,stopping;
} TestStation;
static TestStation station[2];
static int owner;
static unsigned ms;
static const uint8_t address[2][6]={{2,0,0,0,0,1},{2,0,0,0,0,2}};

NestNowView tamagezi_now_poll(uint8_t mode,bool open,bool ready,bool aborting,int64_t now)
{
    TestStation *s=station+owner;
    MixAir *a=&s->air;
    CHECK(now==ms*1000LL);
    if (!open) {
        if (s->live && !s->stopping) {
            s->stopping=true;
            s->close_at=ms+180;
        }
        if (aborting || ms>=s->close_at) s->live=false;
        return (NestNowView){.closing=s->live};
    }
    if (!ready) return (NestNowView){0};
    if (!s->live) {
        mix_air_init(a,s->storage,1+owner+ms*3);
        a->service=mode;
        s->opens++;
        s->live=true;
        s->stopping=false;
        s->open_at=ms+95;
    }
    CHECK(a->service==mode);
    return (NestNowView){.paired=a->linked,.priority=a->local>a->remote,
                         .seen_ms=a->seen_at,.tx=&a->tx,.rx=&a->rx};
}

static void deliver(int k)
{
    TestStation *s=station+k,*other=station+(1-k);
    if (!s->live || ms<s->open_at) return;
    uint8_t to[6],packet[MIX_MTU];
    unsigned n=mix_air_output(&s->air,to,packet,ms);
    if (!n || !other->live || ms<other->open_at) return;
    CHECK(to[0]==255 || !memcmp(to,address[1-k],6));
    /* Lose the first and every ninth data frame. Duplicate the rest. */
    if (n>MIX_HEADER && s->frames++%9==0) return;
    mix_air_input(&other->air,address[k],packet,n,ms);
    if (n>MIX_HEADER) mix_air_input(&other->air,address[k],packet,n,ms);
}

static void pair_run(unsigned duration,int left,int right)
{
    unsigned end=ms+duration;
    for (;ms<end;ms+=2) {
        deliver(0);
        deliver(1);
        for (owner=0;owner<2;owner++) {
            Tgz *m=owner?&reference:&game;
            TgzWire *w=&station[owner].wire;
            NestNowView v=tgz_wire_poll(w,tgz_service(m),w->service!=0,ms*1000LL);
            tgz_wire_run(w,m,2000,owner?right:left,v);
            CHECK(!m->fault && !w->failed);
        }
    }
    CHECK(tgz_state_valid(&game.s) && tgz_state_valid(&reference.s));
}

static void press_pair(int left,int right)
{
    pair_run(130,left,right);
    pair_run(450,0,0);
}

static void pair_start(Tgz a,Tgz b)
{
    memset(station,0,sizeof station);
    ms=0;
    game=a;
    reference=b;
    CHECK(!tgz_service(&game) && !tgz_service(&reference));
    pair_run(120,0,0);
    CHECK(!station[0].opens && !station[1].opens);
}

static void pair_end(void)
{
    for (int i=0;i<2;i++) {
        TestStation *s=&station[i];
        CHECK(s->opens==1 && !s->live && !s->wire.service);
        CHECK(s->wire.sent && s->wire.received && s->air.retries && s->air.duplicates);
    }
}

static unsigned funds(const Tgz *m)
{
    const uint8_t *r=m->s.ram;
    unsigned sum=0;
    for (int offset=0x499;offset>=0x497;offset--) {
        CHECK(r[offset]<0xa0 && (r[offset]&15)<10);
        sum=100*sum+10*(r[offset]>>4)+(r[offset]&15);
    }
    return sum;
}

static Tgz heart_menu(const Tgz *sleeping,int adult)
{
    game=*sleeping;
    tap(1,140,480);
    if (adult) {
        /* Two test fixtures, grown only via the existing EZ request. */
        game.s.ram[0x455]=(game.s.ram[0x455]&127)|(adult==2?128:0);
        CHECK(tgz_ez_care(&game)==TGZ_EZ_OK);
        for (int i=1;i<4;i++) {
            CHECK(tgz_ez_grow(&game)==TGZ_EZ_OK);
            tap(0,0,8500);
            CHECK(game.s.ram[0x457]==i+1);
        }
    }
    for (int i=0;i<10 && game.s.ram[0x83]!=5;i++) tap(1,130,490);
    tap(2,130,830);
    CHECK(game.s.ram[0x80]==0x85 && game.s.ram[0x81]==0x80);
    return game;
}

static void gift_checks(Tgz menu)
{
    menu.s.ram[0x4c0]=3;
    for (int kind=0;kind<2;kind++) {
        pair_start(menu,menu);
        press_pair(1,1);
        press_pair(2,2);
        pair_run(620,0,0);
        CHECK(!station[0].opens && !station[1].opens);
        if (!kind) {
            press_pair(2,1); /* Send / highlight Receive */
            press_pair(2,2); /* Coin / Receive */
            press_pair(2,0); /* 50 */
        } else {
            press_pair(1,2);
            press_pair(2,1); /* Receive / highlight Goods */
            press_pair(0,2);
            press_pair(0,2); /* first item */
        }
        pair_run(6200,0,0);
        pair_end();
        printf("Gifts %d balances %u %u items %u %u tx %02x %02x\n",kind,funds(&game),funds(&reference),game.s.ram[0x4c0],reference.s.ram[0x4c0],game.s.ram[0x466],reference.s.ram[0x466]);
        CHECK(funds(&game)==(kind?1000:950) && funds(&reference)==(kind?1000:1050));
        CHECK(game.s.ram[0x4c0]==(kind?4:3) && reference.s.ram[0x4c0]==(kind?2:3));
    }
    puts("Coin and item delivered once in opposite directions with loss and duplicates.");
}

static void round_check(Tgz menu,int index)
{
    pair_start(menu,menu);
    press_pair(2,2);
    pair_run(600,0,0);
    for (int i=0;i<index;i++) press_pair(1,1);
    CHECK(!station[0].opens && !station[1].opens);
    press_pair(2,2);
    const uint8_t *a=game.s.ram,*b=reference.s.ram;
    for (int i=0;i<180 && (a[0x82]!=0x81 || b[0x82]!=0x81);i++) pair_run(100,0,0);
    CHECK(a[0x82]==0x81 && b[0x82]==0x81 && ((a[0x9f]^b[0x9f])&1));
    CHECK(station[0].air.service==TGZ_NOW_BASE+index);
    pair_run(750,0,0);
    for (int i=0;i<3;i++) press_pair(2,2);
    pair_run(800,0,0);
    CHECK(a[0x5d1]==40 && b[0x5d1]==40);
    press_pair(2,2);
    pair_run(3100,0,0);
    const uint8_t scenes[]={2,3,5,9,3};
    CHECK((a[0x82]&127)==scenes[index] && (b[0x82]&127)==scenes[index]);
    if (!index) press_pair(1,0);
    if (index!=3) press_pair(2,2);
    for (int i=0;i<180 && (station[0].live || station[1].live);i++) {
        if (index && i<40) { press_pair(1,0); pair_run(420,0,0); }
        else pair_run(1000,0,0);
    }
    pair_run(1000,0,0);
    pair_end();
    CHECK(a[0x82]==0x80 && b[0x82]==0x80 && funds(&game)+funds(&reference)==2000);
    printf("Game %d finished on both peers. Balances %u and %u.\n",index+1,funds(&game),funds(&reference));
}

static void disconnect_checks(Tgz menu)
{
    /* Disappearing after pairing cannot recruit another player while
     * the same screen is still waiting for a reply. */
    pair_start(menu,menu);
    owner=0;
    TestStation *s=station;
    const uint8_t mode=TGZ_NOW_GIFT;
    tgz_wire_poll(&s->wire,mode,true,ms*1000LL);
    s->air.linked=true;
    CHECK(tgz_wire_poll(&s->wire,mode,true,ms*1000LL).paired);
    s->air.seen_at=ms;
    ms+=2401;
    CHECK(!tgz_wire_poll(&s->wire,mode,true,ms*1000LL).paired);
    CHECK(!s->live && s->wire.failed && s->wire.blocked);
    tgz_wire_poll(&s->wire,mode,true,ms*1000LL);
    CHECK(!s->live && s->opens==1);
    tgz_wire_poll(&s->wire,0,false,ms*1000LL);
    tgz_wire_poll(&s->wire,mode,true,ms*1000LL);
    CHECK(s->live && s->opens==2 && !s->wire.failed);
    ms+=33001;
    tgz_wire_poll(&s->wire,mode,true,ms*1000LL);
    CHECK(!s->live && !s->wire.service && s->wire.failed);
    menu.s.ram[0x82]=0x81;
    CHECK(tgz_wire_accept(&menu,TGZ_NOW_BASE,0xab));
    CHECK(!tgz_wire_accept(&menu,TGZ_NOW_BASE,0xac));
    puts("Peer loss, blocked replacement, fresh search and timeout passed.");
}

static void link_checks(const Tgz *sleeping)
{
    const Tgz menu=heart_menu(sleeping,0);
    disconnect_checks(menu);
    gift_checks(menu);
    pair_start(menu,menu);
    press_pair(2,2);
    pair_run(650,0,0);
    press_pair(1,0);
    press_pair(2,2);
    pair_run(2100,0,0);
    CHECK(station[0].live && station[1].live && !station[0].air.linked && !station[1].air.linked);
    press_pair(4,4);
    pair_run(1100,0,0);
    CHECK(!station[0].live && !station[1].live);
    puts("Different games stayed isolated. C closed both searches.");
    Tgz first=heart_menu(sleeping,1);
    Tgz second=heart_menu(sleeping,2);
    pair_start(first,second);
    press_pair(1,1);
    press_pair(1,1);
    press_pair(2,2);
    for (int i=0;i<650 && (!(game.s.ram[0x9f]&32) || !(reference.s.ram[0x9f]&32));i++) pair_run(100,0,0);
    pair_end();
    CHECK(game.s.ram[0x80]==0x80 && reference.s.ram[0x80]==0x80);
    CHECK((game.s.ram[0x9f]&32) && (reference.s.ram[0x9f]&32));
    puts("Compatible adults reached the egg on both peers.");
    for (int i=0;i<5;i++) round_check(menu,i);
}
