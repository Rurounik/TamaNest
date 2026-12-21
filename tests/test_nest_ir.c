/* Synthetic UART and SPI events with the entire phone service and T18
 * router. No ROM data, no remote Bluetooth central, no real SDK needed. */
#include <stdio.h>
#include "test_nest_ir_pair.c"
#include "t18_nest_link.h"
#include "t18_game.h"
static int menu=1,room,stage=2,rx=1;
static bool disc,connected;
static uint8_t payload[78];
static unsigned delivered;
static uint64_t ticks=5ULL*T18G_HZ;
unsigned phone_count(void);
void phone_connect(void);
void phone_write(const uint8_t*,unsigned);
void phone_verify(const uint8_t*,unsigned);
void peer_release(void);
void tg18_link_out(const uint8_t*,int);
void tg18_link_ir_arm(void);
void tg18_link_ir_out(uint8_t);
unsigned tg18_link_ir_in_many(uint8_t*,unsigned);
int tg18_link_ir_fast(void);
unsigned tg18_link_ir_tx_room(void);
int t18g_ir_rx_enabled(void) {return rx;}
int t18g_ir_menu(void) {return menu;}
uint32_t t18g_home_byte(void) {return 7;}
int t18g_ram_rd(uint32_t a) {assert(a==7);return room;}
int t18g_ble_discoverable(void) {return disc;}
uint64_t t18g_cycles(void) {return ticks;}
bool t18g_screen_on(void) {return true;}
uint32_t t18g_param_addr(void) {return 1;}
int t18g_param_rd(uint32_t off,int n) {assert(off==0x52 && n==1);return stage;}
void t18g_ble_connect(int c) {connected=c!=0;}
void t18rec_ble(int x,const uint8_t *d,int n) {(void)x;(void)d;(void)n;}
int t18g_ble_from_phone(const uint8_t*d,int n) {
    assert(connected && !mix_now_busy() && n==60 && !memcmp(d,payload,60));
    delivered++;return 1;
}
static void advance(unsigned n) {
    for(unsigned ms=0;ms<n;ms+=2) {
        when+=2;t18link_service();
        assert(!t18ble_on() || (!mix_now_busy() && !t18link_peer_active()));
        if (!t18link_peer_waiting()) ticks+=2*(T18G_HZ/1000);
    }
}
static void frame(void) {
    const uint8_t info[]={0xc0,5,0x34,0x76,0x42,0xc1};
    for(unsigned i=0;i<sizeof info;i++) tg18_link_ir_out(info[i]);
}
static void phone(void) {
    unsigned before=phone_count(),count=delivered;
    disc=true;tg18_link_ir_arm();advance(80);
    assert(phone_count()==before+1 && !t18link_peer_active());
    phone_connect();advance(10);
    assert(connected);
    phone_write(payload,60);advance(4);assert(delivered==count+1);
    tg18_link_out(payload,78);advance(4);
    phone_verify(payload,78);
    frame();tg18_link_ir_arm();advance(4);assert(!mix_now_busy());
}
int main(void) {
    for(unsigned i=0;i<sizeof payload;i++) payload[i]=i+7;
    advance(1000);assert(!t18link_on()); /* browsing is silent */
    room=1;menu=0;tg18_link_ir_arm();advance(40);
    room=0;stage=0;tg18_link_ir_arm();advance(40);assert(!opens);
    stage=1;menu=1;
    /* Cold peer start. An immediate first byte never pauses ARM. */
    tg18_link_ir_arm();tg18_link_ir_out(0x42);blocked=true;
    uint64_t before=ticks;advance(2000);
    assert(ticks-before==2ULL*T18G_HZ && !phone_count() && !opens);
    blocked=false;advance(30);
    uint8_t buf[64];assert(opens==1 && nest_ir_pop(&out,buf) && buf[0]==0x42);
    paired=true;advance(2);
    assert(tg18_link_ir_fast() && tg18_link_ir_tx_room()==NEST_IR_CAP);
    assert(nest_ir_push(&in,payload,12));advance(2);
    assert(nest_ir_push(&in,payload+12,20));
    assert(tg18_link_ir_in_many(buf,16)==12 && !memcmp(payload,buf,12));
    assert(!tg18_link_ir_in_many(buf,16));advance(2);
    assert(tg18_link_ir_in_many(buf,16)==16 && !memcmp(buf,payload+12,16));
    assert(tg18_link_ir_in_many(buf,16)==4);
    frame();advance(200);assert(t18link_peer_waiting());
    assert(nest_ir_push(&in,payload,1));advance(2);
    assert(!t18link_peer_waiting() && tg18_link_ir_in_many(buf,1)==1);
    frame();advance(200);assert(t18link_peer_waiting());
    stale=true;advance(2);assert(!t18link_peer_waiting());stale=false;
    assert(nest_ir_push(&in,payload,20)); /* must not leak into BLE */
    phone();assert(closes==1 && !tg18_link_ir_fast());
    disc=false;advance(2);tg18_link_ir_arm();tg18_link_ir_out(0x55);
    advance(50);assert(!mix_now_busy() && t18ble_on());
    advance(350);assert(opens==2 && !connected && !t18ble_on());
    assert(!nest_ir_count(&in) && nest_ir_count(&out)==1 && nest_ir_pop(&out,buf) && buf[0]==0x55);
    phone();disc=false;advance(2500);
    assert(!t18link_on() && !connected && closes==2);
    menu=-1;tg18_link_ir_arm();advance(100);assert(opens==3);
    t18link_stop_now();assert(!t18link_on() && closes==3);
    peer_release();
    puts("PASS SPI phone GATT 60/78, IR startup B, FIFO snapshot, lost peer, App/IR handoffs, reset");
}
