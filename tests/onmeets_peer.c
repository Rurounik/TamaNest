/* Each copy is linked with an isolated T18 core and the R17 worker step. */
#define PAIR_TEST
#define main single_t18_main
#include "onmeets_local.c"
#undef main
void peer_open(const char *path)
{
    static uint8_t rom[TG18_FLASH_SIZE];
    const uint8_t *blk[128];
    FILE *f=fopen(path,"rb");
    assert(f && fread(rom,1,sizeof rom,f)==sizeof rom);
    fclose(f);
    for (int i=0;i<128;i++) blk[i]=rom+65536*i;
    assert(t18g_open(blk,NULL));
    t18g_set_cpu_k(4); t18g_set_native_rate(40); t18g_set_draw_mode(2);
    t18_hle_q=t18_fp_q=16;
    s_fast_menus=true;
}
void peer_step(int mask)
{
    bool active=t18link_on();
    t18link_service();
    if (active!=t18link_on()) {
        printf("guest at %d ms link %s ",guest_ms,t18link_on()?"start":"end");
        printf("menu=%d uart=%d home=%d stage=%d\n",t18g_ir_menu(),t18g_ir_rx_enabled(),t18g_ram_rd(t18g_home_byte()),eg_read(0x52,1));
    }
    if (!t18link_peer_waiting()) step(mask,2000);
    /* The separate audio replay covers playback. Consume events here. */
    s_tone_tail=s_tone_head;
}
void peer_status(void)
{
    printf("stage=%d home=%d menu=%d UART=%d screen=%d\n",eg_read(0x52,1),
        t18g_ram_rd(t18g_home_byte()),t18g_ir_menu(),t18g_ir_rx_enabled(),t18g_screen_on());
}
bool peer_home(void) {return t18g_ir_menu()==0 && t18g_ram_rd(t18g_home_byte())==1;}
/* Use the native evolution path on disposable, in-memory saves only. */
void peer_prepare(unsigned target)
{
    t18g_set_time(2026,12,20,12,0,0);
    for (int i=0;i<1200;i++) peer_step(0);
    for (int n=1;n<(int)target;n++) {
        t18_pet_job(NULL); assert(t18_job_ok);
        ezgrow_arm_job((void *)(uintptr_t)n);
        assert(ezgrow_state()==EG_ARMED);
        for (int i=0;i<35000 && eg_read(0x52,1)==n;i++) peer_step(0);
        int w=0;
        for (;w<50000;w++) {
            if (ezgrow_state()==EG_IDLE && peer_home() && t18g_screen_on() && t18g_sleep_state()<2) break;
            peer_step(w>=13500 && w%600<50 ? 2:0);
        }
        assert(w<50000 && eg_read(0x52,1)==n+1);
    }
    t18_pet_job(NULL);
    t18_pet_job((void*)(uintptr_t)12346);
    assert(t18_job_ok);
    for (int j=0;j<1200;j++) peer_step(0);
}
int peer_pts(void) {return eg_read(0x20,2);}
void peer_capture(char side,int n)
{
    if (!getenv("NEST_CAPTURE")) return;
    char path[64];
    snprintf(path,sizeof path,"%c-%02d.raw",side,n);
    FILE*f=fopen(path,"wb");assert(f);
    assert(fwrite(s_ready,1,sizeof s_ready,f)==sizeof s_ready);
    fclose(f);
}
