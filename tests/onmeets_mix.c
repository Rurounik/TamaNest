/* Cross-family replay. Use the Meets ROM's own M!X option. */
#define main single_mix_main
#include "mix_local.c"
#undef main
#define MIX_ACTIVE tc_mix_ir_enabled(&guest)
#include "mix_radio.c"
void a_peer_open(const char *);
void a_peer_step(int);
void a_peer_capture(char,int);
uint64_t a_peer_stats(int);
void a_t18g_close(void);
bool a_t18g_wonder(void);
void b_mix_now_tx(uint8_t);
int b_mix_now_rx(uint8_t *);
bool b_mix_now_reply_pending(void);
unsigned b_phone_count(void) {return 0;}
static int play;
static unsigned tx,rx;
static void serial_out(uint8_t b) {tx++;b_mix_now_tx(b);}
static int serial_in(uint8_t *b) {int n=b_mix_now_rx(b);rx+=n;return n;}
static void step(unsigned ms,int a,int b)
{
    for (unsigned t=0;t<ms;t++) {
        if (!play) {
            if (t%2==0) a_peer_step(a);
            continue;
        }
        radio_begin_tick();
        if (t%2==0) a_peer_step(a);
        tc_mix_reply_pending=tc_mix_ir_enabled(&guest) && b_mix_now_reply_pending();
        run_ms(1,b);
    }
}
static void rest(unsigned ms) {step(ms,0,0);}
static void key(int a,int b) {step(100,a,b);rest(500);}
static void both(int k,int n) {while (n--) key(k,0);}
static void snap(int n) {
    a_peer_capture('L',n);
    if (!getenv("NEST_CAPTURE")) return;
    char path[64];snprintf(path,sizeof path,"R-%02d.raw",n);
    FILE *f=fopen(path,"wb");assert(f);fwrite(s_gram,1,sizeof s_gram,f);fclose(f);
}
int main(int argc,char **argv) {
    assert(argc==3);
    setbuf(stdout,NULL);radio_start();
    a_peer_open(argv[1]);assert(!a_t18g_wonder());
    rest(14000);both(2,1);both(1,10);both(2,4);rest(1500);
    key(0,1);both(2,2);rest(1000);key(0,1);both(2,9);rest(4000);
    both(2,18);rest(5000);both(2,6);rest(104000);both(2,1);rest(3000);
    both(2,1);rest(5000);both(2,1);rest(25000);both(2,1);rest(4000);
    both(2,1);rest(2000);both(1,4);both(2,1);rest(1400);
    both(1,1);both(2,1);rest(1000);
    assert(!a_station_starts() && !a_phone_count());
    FILE*f=fopen(argv[2],"rb");assert(f && fread(rom,1,sizeof rom,f)==sizeof rom);fclose(f);
    tc_profile_mix(&guest.dev);begin();
    run_ms(9500,0);press(1);
    for(int k=0;k<32;k++) {if(k==18) press(1);press(2);}
    run_ms(76000,0);for(int k=0;k<4;k++) press(1);
    press(2);run_ms(1200,0);press(2);run_ms(600,0);
    tc_mix_tx=serial_out;tc_mix_rx=serial_in;
    play=1;snap(0);
    key(0,2);rest(1000);snap(1);
    key(2,0);
    for (int i=2;i<42;i++) {rest(1000);snap(i);}
    uint64_t a=a_peer_stats(0);
    printf("M!X tx %u rx %u\n",tx,rx);
    assert((a>>32)==rx && (uint32_t)a==tx);
    assert(rx>35000 && tx>35000);
    assert(!a_phone_count() && a_station_starts()==1 && b_station_starts()==1);
    radio_finish();a_peer_release();a_t18g_close();
    puts("PASS Fantasy Meets and M!X");
}
