/* Linux only. A separate stack runs each copy of the production task until
 * it calls vTaskDelay. The test controls the radio callback delivery clock. */
#include <ucontext.h>
#include "mix_now_mock.h"
extern int station_send(int side,const uint8_t *p,unsigned n);
static int tx_result,tx_pending;
static int esp_now_send(const uint8_t *dst,const uint8_t *p,size_t n)
{
    assert(hw==3 && rcb && tcb && n>=MIX_HEADER && n<=MIX_MTU && !tx_pending);
    if (dst[0]!=255) assert(peer_added && !memcmp(dst,remote_mac,6));
    else assert(n==MIX_HEADER);
    tx_result=station_send(SIDE,p,(unsigned)n);tx_pending=1;return 0;
}
#include "mix_now.c"

static ucontext_t caller,task;
static uint8_t stack[96*1024];
static unsigned ready_at;
static int running;
static void run_task(void) { worker(NULL);worker=NULL;running=0; }
static void vTaskDelay(unsigned n) {
    ready_at=tick+n;
    assert(!swapcontext(&task,&caller));
}
void station_receive(const uint8_t *p,unsigned n)
{
    esp_now_recv_info_t info={remote_mac};
    if (rcb) rcb(&info,p,(int)n);
}
#ifdef T18_PAIR
unsigned station_ms(void) {return tick;}
unsigned station_starts(void) {return starts;}
void station_quiet(void) {
    assert(!running && !worker && !storage && !heap && !hw && !rcb && !tcb);
    assert(!mix_now_busy() && starts==(unsigned)worker_deleted);
}
#endif
void station_poll(unsigned ms,bool uart,unsigned period)
{
    tick=ms;
    if (tx_pending) { if (tcb) tcb(NULL,tx_result);tx_pending=0; }
#ifdef T18_PAIR
    (void)uart;
#else
    if (uart || mix_now_busy() || storage) mix_now_service(uart,ms>=20+SIDE*25,esp_timer_get_time());
#endif
    if (!worker) return;
    if (!running) {
        if (SIDE) remote_mac[5]=1;
        if (starts==1) session=0xe102+SIDE*617;
        assert(!getcontext(&task));
        task.uc_stack.ss_sp=stack;
        task.uc_stack.ss_size=sizeof stack;
        task.uc_link=&caller;
        makecontext(&task,run_task,0);
        running=1;
        ready_at=tick+30+SIDE*64;
    }
    if (ms>=ready_at && ms%period==0) assert(!swapcontext(&caller,&task));
}
void station_check(unsigned cycles)
{
    assert(!running && !worker && !storage && !heap && !hw && !rcb && !tcb);
    assert(!mix_now_busy() && starts==cycles && worker_deleted==(int)cycles);
    assert(link_state.linked && !overflow && mix_air_drained(&link_state));
    assert(!nest_ir_count(&link_state.rx));
    fprintf(stderr,"station %d TX %u RX %u retries %u duplicates %u\n",SIDE,
        link_state.sent,link_state.received,link_state.retries,link_state.duplicates);
}
