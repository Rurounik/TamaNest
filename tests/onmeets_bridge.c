#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#define tg18_link_ir_out uart_send
#define tg18_link_ir_in_many uart_read
#include "t18_nest_link.c"
#undef tg18_link_ir_out
#undef tg18_link_ir_in_many
static uint8_t outgoing[262144],incoming[262144];
static unsigned wrote,took;
void tg18_link_ir_out(uint8_t b) {
    if (!phone) {assert(wrote<sizeof outgoing);outgoing[wrote++]=b;}
    uart_send(b);
}
unsigned tg18_link_ir_in_many(uint8_t*d,unsigned n) {
    unsigned got=uart_read(d,n);
    assert(took+got<=sizeof incoming);
    for(unsigned j=0;j<got;j++) incoming[took++]=d[j];
    return got;
}
const uint8_t *peer_bytes(bool out,unsigned *n) {
    *n=out?wrote:took;
    return out?outgoing:incoming;
}

unsigned station_ms(void);
unsigned phone_count(void);
int64_t esp_timer_get_time(void) { return station_ms()*1000LL; }
static int allocations;
void *heap_caps_malloc(size_t n,unsigned c) {assert(c==MALLOC_CAP_SPIRAM);allocations++;return malloc(n);}
void heap_caps_free(void *p) {if (p) {allocations--;free(p);}}
size_t heap_caps_get_free_size(unsigned caps) {(void)caps;return 66000;}
size_t heap_caps_get_largest_free_block(unsigned caps) {(void)caps;return 24000;}
bool t18_bt_lend_memory(void) {abort();}
bool t18_bt_shrink_memory(size_t n) {(void)n;abort();}
void t18_bt_unlend_memory(void) {abort();}
void t18_bt_unshrink_memory(void) {abort();}
bool t18_peer_dma_ready(void) {return esp_timer_get_time()-started>=16000;}
uint64_t peer_stats(int idx) {
    printf("side %d tx=%u rx=%u holds=%u expired=%u\n",idx,sent_bytes,read_bytes,holds,turn.expired);
    assert(!turn.expired && !overflow && !t18ble_on());
    return ((uint64_t)sent_bytes<<32)|read_bytes;
}
void peer_release(void) {
    assert(!t18link_on());
    t18link_stop_now();t18ble_release();assert(!allocations);
}
