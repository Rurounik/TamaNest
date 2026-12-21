/* Host only. Drive an ESP-NOW station with the actual worker, its SDK
 * callbacks, and an independent endpoint with a virtual clock. */
#include "mix_now_mock.h"
static MixAir remote;
static uint8_t peer_mem[2*NEST_IR_CAP];
static int stall;
static int dropped;
static int esp_now_send(const uint8_t *dst,const uint8_t *p,size_t n) {
    assert(hw==3 && rcb && tcb && n>=MIX_HEADER && n<=MIX_MTU);
    if (stall) return 0;
    if (dst[0]!=255) assert(peer_added && !memcmp(dst,remote_mac,6));
    else assert(n==MIX_HEADER);
    if (n>MIX_HEADER && !dropped++) { tcb(NULL,1);return 0; }
    mix_air_input(&remote,local_mac,p,n,tick);
    tcb(NULL,ESP_NOW_SEND_SUCCESS);return 0;
}
#include "mix_now.c"

static int got,retried,recover;
static void vTaskDelay(unsigned n)
{
    if (n==60) {
        assert(init_fail && !retried && !hw && !rcb && !tcb);
        retried=1;init_call=0;
        if (recover) init_fail=0;
        return;
    }
    assert(n==1 && ++tick<900);
    if (stall) return;
    assert(rcb && tcb && mix_now_busy());
    uint8_t dst[6],packet[MIX_MTU],d;
    esp_now_recv_info_t info={remote_mac};
    unsigned len=mix_air_output(&remote,dst,packet,tick);
    if (len) {
        rcb(&info,packet,(int)len);
        memset(packet,0,sizeof packet); /* callback must copy */
    }
    if (tick==10) mix_now_tx(0xc1);
    if (tick==12) { d=0xa5; assert(nest_ir_push(&remote.tx,&d,1)); }
    if (mix_now_rx(&d)) {assert(!got && d==0xa5);got++;}
    if (tick==100) {
        assert(got==1 && read_flag(&tx_failed)==1 && remote.received==3);
        assert(nest_ir_pop(&remote.rx,&d) && d==0x11);
        assert(nest_ir_pop(&remote.rx,&d) && d==0x22);
        assert(nest_ir_pop(&remote.rx,&d) && d==0xc1);
        mix_now_service(false,false,100000);
        assert(mix_now_busy());
    }
}
static void run(void)
{
    assert(worker && !worker_deleted);
    tick=got=dropped=init_call=retried=0;
    mix_air_init(&remote,peer_mem,0xf374);
    worker(NULL);worker=NULL;
    assert(worker_deleted==1 && !live && !hw && !rcb && !tcb && !peer_added);
    worker_deleted=0;
    mix_now_shutdown();
    assert(!mix_now_busy() && !heap && !storage && !early_n && !bound);
}
static void test_reply_time(void)
{
    /* No discovery hold, no change before a full ACK, no delay for
     * small requests. Exercise callback skew and 32-bit clock wrap. */
    uint8_t block[64]={0},byte;
    uint32_t t=UINT32_MAX-20u;
    block[63]=0xc1;
    mix_air_init(&link_state,peer_mem,124);
    bound=true;publish(&live,1);publish(&peer_seen,t);
    for (int j=0;j<64;j++) mix_now_tx(block[j]);
    nest_ir_consume(&link_state.tx,64);
    check_reply(t);check_reply(t+300);
    assert(!mix_now_reply_pending());
    assert(nest_ir_push(&link_state.rx,block,1) && mix_now_rx(&byte));
    mix_now_tx(0xc1);nest_ir_consume(&link_state.tx,1);
    check_reply(t);check_reply(t+300);
    assert(!mix_now_reply_pending());
    for (int j=0;j<64;j++) mix_now_tx(block[j]);
    check_reply(t);check_reply(t+300);
    assert(!mix_now_reply_pending());
    nest_ir_consume(&link_state.tx,64);
    publish(&peer_seen,t+1);
    check_reply(t);check_reply(t+119);assert(!mix_now_reply_pending());
    check_reply(t+120);assert(mix_now_reply_pending());
    assert(nest_ir_push(&link_state.rx,block,1) && mix_now_rx(&byte));
    assert(!mix_now_reply_pending());
    for (int j=0;j<64;j++) mix_now_tx(block[j]);
    nest_ir_consume(&link_state.tx,64);
    check_reply(t);check_reply(t+300);assert(mix_now_reply_pending());
    check_reply(t+901);assert(!mix_now_reply_pending());
    for (int j=0;j<64;j++) mix_now_tx(block[j]);
    nest_ir_consume(&link_state.tx,64);
    check_reply(t);publish(&peer_seen,t+5799);
    check_reply(t+5799);assert(mix_now_reply_pending());
    check_reply(t+5800);assert(!mix_now_reply_pending());
    publish(&live,0);bound=false;
    mix_now_shutdown();
    puts("PASS late reply requires data, ACK and a live peer, with bounded recovery");
}
int main(void)
{
    test_reply_time();
    for (init_fail=1;init_fail<=11;init_fail++) {
        mix_now_service(true,true,0);run();
        assert(retried && init_call==init_fail && tick==0);
    }
    init_fail=0;
    mix_now_service(true,true,0);
    mix_now_service(false,false,1000);
    run();assert(!init_call);
    fail_create=1;
    mix_now_service(true,true,0);
    assert(!heap && !worker && mix_now_busy());
    fail_create=0;fail_heap=1;
    mix_now_service(true,true,51000);
    assert(!heap && !worker);
    fail_heap=0;mix_now_shutdown();
    for (int i=0;i<10;i++) {
        unsigned before=starts;
        mix_now_tx(0x11);
        mix_now_service(true,false,0);
        mix_now_tx(0x22);
        assert(!worker && !heap && before==starts);
        mix_now_service(true,true,5000);
        assert(heap && starts==before+1 && bound);
        run();assert(tick>=100+DRAIN_MS && tick<=100+CLOSE_MS);
    }
    recover=1;init_fail=9;
    mix_now_tx(0x11);mix_now_tx(0x22);
    mix_now_service(true,true,0);run();assert(retried && got==1 && tick>=100+DRAIN_MS);
    stall=1;mix_now_service(true,true,0);run();assert(tick==601);
    puts("PASS driver double: 11 startup faults, retry, creation, allocation, cancellation, early UART, failed TX, 10 reopen cycles, lost callback");
}
