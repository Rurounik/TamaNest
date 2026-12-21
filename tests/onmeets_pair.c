/* Two real, independently booted ARM guests. Only the radio/controller,
 * driver timing, hardware display, memory and audio sink are simulated. */
#include "mix_radio.c"
#define PEER_API(p) void p##peer_open(const char *); void p##peer_step(int); \
    void p##peer_prepare(unsigned); void p##peer_capture(char,int); int p##peer_pts(void); \
    bool p##t18g_wonder(void); const uint8_t *p##peer_bytes(bool,unsigned*); void p##peer_status(void); uint64_t p##peer_stats(int); void p##t18g_close(void);
PEER_API(a_)
PEER_API(b_)
static void step(unsigned ms,int a,int b)
{
    for (unsigned t=0;t<ms;t+=2) {
        radio_begin_tick(); radio_begin_tick();
        a_peer_step(a);
        b_peer_step(b);
    }
}
static void rest(unsigned n) {step(n,0,0);}
static void key(int a,int b) {step(100,a,b);rest(500);}
static void both(int k,int n) {while (n--) key(k,k);}
static int seq;
static void snapshot(void) {a_peer_capture('L',seq); b_peer_capture('R',seq++);}
static int mask(char c) {return c=='A'?1:c=='B'?2:c=='C'?4:0;}
static void actions(const char *a,const char *b) {
    while (*a || *b) {
        step(100,mask(*a),mask(*b));rest(1250);snapshot();
        if (*a) a++;
        if (*b) b++;
    }
}
static void back(void) {
    for (int i=0;i<8 && (!a_peer_home() || !b_peer_home());i++) {
        key(a_peer_home()?0:4,b_peer_home()?0:4);rest(600);
    }
    rest(2500);
    assert(a_peer_home() && b_peer_home() && !a_t18link_on() && !b_t18link_on());
}
static void entry(void) {both(1,4);both(2,1);rest(1400);snapshot();}
static const char *app(bool wg,bool gift) {
    return wg ? (gift?"AABAB":"AABB"):(gift?"AAABAB":"AAABB");
}
static void phone_trial(bool gift) {
    entry();
    actions(app(a_t18g_wonder(),gift),app(b_t18g_wonder(),gift));
    assert(a_t18ble_on() && b_t18ble_on());
    actions("C","C");
    back();
}
int main(int argc,char **argv)
{
    assert(argc==3 || argc==4);
    const char *mode=argc==4?argv[3]:"play";
    bool travel=!strcmp(mode,"travel"),item=!strcmp(mode,"item"),phone=!strcmp(mode,"phone");
    bool reverse=!strcmp(mode,"reverse"),early=!strcmp(mode,"early");
    if (!(travel || item || phone || reverse || early || !strcmp(mode,"play"))) {
        fprintf(stderr,"Expected play, reverse, early, phone, item or travel\n");
        return 2;
    }
    setbuf(stdout,NULL);
    radio_start();
    a_peer_open(argv[1]); b_peer_open(argv[2]);
    rest(14000);both(2,1);both(1,10);both(2,4);rest(1500);
    key(0,1);both(2,2);rest(1000);key(0,1);both(2,9);rest(4000);
    both(2,18);rest(5000);both(2,6);rest(104000);both(2,1);rest(3000);
    both(2,1);rest(5000);both(2,1);rest(25000);both(2,1);rest(4000);
    a_peer_status(); b_peer_status();
    assert(!a_station_starts() && !b_station_starts() && !a_phone_count() && !b_phone_count());
    both(2,1);rest(2000);
    if (phone) {
        phone_trial(false);phone_trial(true);
        assert(!a_station_starts() && !b_station_starts());
        assert(a_phone_count()==2 && b_phone_count()==2);
        entry();
        actions(a_t18g_wonder()?"AB":"AAB",b_t18g_wonder()?"AB":"AAB");
        rest(1600);
        assert(a_station_starts()==1 && b_station_starts()==1);
        assert(!a_t18ble_on() && !b_t18ble_on());
        back();
        phone_trial(false);
        assert(a_phone_count()==3 && b_phone_count()==3);
        assert(a_station_starts()==1 && b_station_starts()==1);
    }
    if (travel || item) {
        a_peer_prepare(2);b_peer_prepare(2);
        assert(!a_station_starts() && !b_station_starts());
    }
    if (item) {
        int before=a_peer_pts();
        actions(a_t18g_wonder()?"AAAAAABBBBBBBBBBABBAB.......C.....":"AAAAAABBBBBBBBABBAB.......C.....",".........................B");
        printf("shop cost %d\n",before-a_peer_pts());
        assert(a_peer_pts()<before);
        assert(a_peer_home() && b_peer_home());
    }
    entry();
    if (travel) {
        actions("BAAABABB","BAAABB");
    } else if (item) {
        actions("BABBBAABBB","BABA....B");
    } else {
        both(2,1);rest(1000);both(2,1);rest(early?720:1700);
        key(reverse?0:2,reverse?2:0);
    }
    for (int j=0;j<20;j++) {rest(1000);snapshot();}
    a_peer_status(); b_peer_status();
    unsigned len[4];
    const uint8_t *a_out=a_peer_bytes(true,&len[0]),*b_in=b_peer_bytes(false,&len[1]);
    const uint8_t *b_out=b_peer_bytes(true,&len[2]),*a_in=a_peer_bytes(false,&len[3]);
    printf("UART byte comparison %u/%u %u/%u\n",len[0],len[1],len[2],len[3]);
    assert(len[0]==len[1] && len[2]==len[3] && !memcmp(a_out,b_in,len[0]) && !memcmp(b_out,a_in,len[2]));
    uint64_t out=a_peer_stats(0),in=b_peer_stats(1);
    assert((out>>32)>40000 && (in>>32)>40000);
    assert((out>>32)==(uint32_t)in && (in>>32)==(uint32_t)out);
    rest(6000);
    a_peer_status(); b_peer_status();
    /* Let the post-transfer scene finish. Dismiss only on the side that
     * is still in a scene. A game already at home receives no more keys. */
    extern bool a_peer_home(void), b_peer_home(void);
    for (unsigned n=0;n<80 && (!a_peer_home() || !b_peer_home());n++) {
        int k = n%3==2 ? 4 : 2;
        key(a_peer_home()?0:k,b_peer_home()?0:k); rest(600);
    }
    rest(2700);
    assert(a_peer_home() && b_peer_home());
    a_peer_status(); b_peer_status();
    radio_finish();
    assert(a_station_starts()==1u+phone && b_station_starts()==1u+phone);
    assert(a_phone_count()==(phone?3u:0u) && b_phone_count()==(phone?3u:0u));
    printf("PASS %s\n",mode);
    a_peer_release(); b_peer_release();
    a_t18g_close(); b_t18g_close();
    return 0;
}
