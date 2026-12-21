/* R22 display test. Reject everything except internal strip buffers.
 * All pixels are simulated in memory. No SDK or device is needed. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "wg_panel.h"

#define MALLOC_CAP_SPIRAM 1
#define MALLOC_CAP_8BIT 2
static bool low_ram,alloc_fail,s_game_restored;
#define heap_caps_get_free_size(caps) (low_ram?0u:6000000u)
#define heap_caps_malloc(n,caps) (alloc_fail?NULL:malloc(n))
#define SCR_W 480
#define SCR_H 480
#define STRIP_BYTES 12288
#define GRAM_W 128
#define GRAM_H 128
#define FX_GRID 1
#define ESP_OK 0
typedef int esp_err_t;
#define cls_is_pmini() false
#define cls_pm_layout(n) (void)(n)
#define colour_fx_on() (fx_enabled)
#define ESP_LOGI(...) ((void)0)
#define xSemaphoreTake(...) ((void)0)
#define xSemaphoreGive(x) signal_set(x)
#define s_ready_mtx 0
#define s_present_req 1
#define r02_colour_active(e) false
#define t18g_wonder() (is_wonder)
#define game_second_strip() NULL
#define esp_lv_adapter_set_dummy_draw(d,on) ((void)0)
#define bezel_draw() ((void)0)
#define battery_draw() ((void)0)
#define game_clock_draw() ((void)0)
#define bars_draw() ((void)0)
#define cls_pad_count() 0
#define pad_border_draw() ((void)0)
#define skin_hi_build() ((void)0)
#define low_power(on) ((void)0)
#define panel_sleep() ((void)0)
#define panel_wake_begin() ((void)0)
#define panel_wake_end() ((void)0)
#define bsp_display_brightness_set(v) (brightness=(v))
static uint32_t now_us,signals;
static int64_t esp_timer_get_time(void) {return ++now_us;}
static void signal_set(unsigned sig) {if(sig==s_present_req) signals++;}
static const bool s_cls=false,s_t18=true,s_live_hold=false,s_cls_scr_on=false;
static bool s_ready_new,s_show_all,s_lcd_off_shown,s_t18_scr_on,s_present_on,s_vlcd_direct;
static bool is_wonder,fx_enabled,peer_strip_request,s_clock_redraw,s_bars_redraw,s_bat_redraw;
static bool s_skin_scr480,s_skin_hi_dirty,s_pad_redraw,s_r02_frame_valid,s_r02_frame_inv;
static uint8_t s_r02_frame_madctl;
static int s_size_q,s_area,s_ax,s_lcd_fx,s_filter_strength,s_pixel_filter,s_skin_hi_n;
static uint32_t s_pr_rows,s_sm_blit_us,s_sm_strips,s_sm_px,s_t18_pic_n,s_t18_wake_pic0;
static int64_t s_scr_on_t;
static struct {struct {int disp_on,sleep_out,madctl,inverted;} lcd;} *s_emu;
static uint16_t normal[65536],grid_map[65536],*s_col_lut=normal,*s_grid_lut=grid_map;
static uint16_t s_shown[128][128],s_ready[128][128],s_pstart[129];
static uint16_t strips[2][STRIP_BYTES/2],*s_strip=strips[0];
static uint8_t s_srcx[480],s_edge[480];
static void *s_disp=(void*)1;
static int s_brightness=70,brightness;
static uint16_t screen[480][480],ref[480][480],picture[128][128];
static unsigned count,pixels,fail_at;
static bool bad_fence,mutate,must_wait,check_stage;
static void inspect_prepared(void);
static uint16_t *pending;
static int left,top,width,height;

static void panel_fill_black(int x,int y,int x1,int y1)
{
    assert(!pending && !x && !y && x1==480 && y1==480);
    memset(screen,0,sizeof screen);
}
static void consume(void)
{
    if(!pending) return;
    for (int i=0;i<height;i++) memcpy(screen[top+i]+left,pending+i*width,width*2);
    pending=NULL;
}
static int panel_cmd(uint8_t c)
{
    assert(!c);
    consume();
    if(bad_fence) { bad_fence=false;return -1; }
    return ESP_OK;
}
static int esp_lv_adapter_dummy_draw_blit(void *d,int x,int y,int a,int b,void *src,bool wait)
{
    assert(d && x>=0 && y>=0 && a<=480 && b<=480 && x<a && y<b && !((x|y|a|b)&1));
    assert(src==strips[0] || src==strips[1]);
    assert((a-x)*(b-y)*2<=STRIP_BYTES && pending!=src);
    assert(!must_wait || wait);
    if (check_stage && count==0) inspect_prepared();
    consume();
    if(++count==fail_at) return -1;
    left=x; top=y; width=a-x; height=b-y;
    pixels+=width*height;
    pending=src;
    if (mutate) {
        /* A different frame becomes ready halfway through the send. */
        mutate=false;
        memset(s_ready,0x3c,sizeof s_ready);
    }
    if (wait) consume();
    return ESP_OK;
}
#include "render.inc"
static void inspect_prepared(void)
{
    assert(wg_lines);
    for (int y=0;y<s_area;y++)
        assert(!memcmp(wg_lines->pixels[wg_lines->row[y]],ref[s_ax+y]+s_ax,s_area*2));
}

static void start(bool wg,bool dual)
{
    free(wg_lines);wg_lines=NULL;
    assert(!pending);
    memset(s_ready,0,sizeof s_ready);
    memset(s_shown,0xf2,sizeof s_shown);
    is_wonder=wg;
    s_strip2=dual ? strips[1] : NULL;
    s_t18_scr_on=true;
    s_t18_wake_pic0=s_t18_pic_n;
    s_ready_new=must_wait=bad_fence=mutate=false;
    count=pixels=signals=fail_at=0;
    brightness=s_brightness;
    size_tables();
    game_display_begin();
    assert(s_show_all && s_present_on && wg_disp.active==wg);
}
static void publish(void)
{
    memcpy(s_ready,picture,sizeof picture);
    count=pixels=0;s_t18_pic_n++;s_ready_new=true;
}
static void verify(void)
{
    assert(!pending && !s_show_all && !s_ready_new && !s_lcd_off_shown);
    assert(brightness==s_brightness && wg_disp.first);
    assert(!memcmp(screen,ref,sizeof ref));
}
static void run(bool dual)
{
    /* Unmodified transport selection for the other games as reference. */
    start(false,dual);
    publish();game_present();
    assert(!pending && pixels==(unsigned)s_area*s_area);
    memcpy(ref,screen,sizeof ref);
    if (!fx_enabled) {
        unsigned nz=0;
        for(int y=0;y<s_area;y++) for(int x=0;x<s_area;x++) {
            uint16_t px=screen[s_ax+y][s_ax+x];
            assert(px==__builtin_bswap16(picture[y*128/s_area][x*128/s_area]));
            nz+=px!=0;
        }
        assert(nz);
    }
    start(true,dual);
    game_present();  /* Empty startup frame. */
    assert(!wg_disp.first && !signals);
    publish();mutate=true;
    wg_disp.ticket=(WgTicket){1,2,21};wg_disp.pending=21;
    game_present();verify();
    assert(wg_disp.shown==21 && !wg_disp.pending && pixels==(unsigned)s_area*s_area);
    publish();game_present();assert(!count);verify();
    s_ready[127][127]^=1;game_present();assert(count==1 && !pending);
    /* No scaling or source accesses after submit. Change all rows in
     * the producer during the first strip, including the bottom one. */
    assert(!wg_disp.staged);
    memset(s_shown,0x55,sizeof s_shown);
    check_stage=mutate=true;publish();game_present();verify();check_stage=false;
    assert(wg_disp.staged==1 && wg_disp.send_us && wg_disp.compose_us);
    /* Exercise non-zero X/Y and edges in the middle of a scaled pixel. */
    for (int y=13;y<107;y++) for(int x=9;x<112;x++) s_shown[y][x]^=0xffff;
    publish();game_present();verify();
    assert(wg_disp.staged==2 && pixels<(unsigned)s_area*s_area);
    peer_strip_request=true;
    memset(s_shown,0x55,sizeof s_shown);
    publish();game_present();verify();
    assert(wg_disp.staged==2);
    peer_strip_request=false;
    /* Switch off and wake first with an empty buffer, then a real frame. */
    s_t18_scr_on=false;game_present();assert(!brightness && s_lcd_off_shown);
    s_t18_scr_on=true;s_t18_wake_pic0=s_t18_pic_n;
    memset(s_ready,0,sizeof s_ready);
    game_present();assert(!brightness && s_lcd_off_shown);
    publish();game_present();verify();
    for (int i=0;i<2;i++) {
        start(true,dual);publish();game_present();verify();
        low_ram=i==0;alloc_fail=i==1;
        memset(s_shown,0x55,sizeof s_shown);
        publish();game_present();verify();
        assert(!wg_lines && !wg_disp.staged);
        low_ram=alloc_fail=false;
    }
    for(unsigned i=0;i<(dual?3u:2u);i++) {
        start(true,dual);publish();game_present();verify();
        memset(s_shown,0x55,sizeof s_shown);
        publish();
        if (i==2) bad_fence=true; else fail_at=i?4:1;
        game_present();
        assert(wg_lines && !pending && wg_disp.retry && wg_disp.failures==1 && signals==1);
        count=fail_at=pixels=0;must_wait=true;
        game_present();verify();
        assert(!wg_disp.retry && pixels==(unsigned)s_area*s_area);
    }
    /* The first visible frame fails, with no follow-up game write. */
    for(unsigned i=0;i<(dual?3u:2u);i++) {
        start(true,dual);publish();
        if(i==2) bad_fence=true; else fail_at=i?4:1;
        game_present();
        assert(!pending && wg_disp.failures==1 && !wg_disp.first);
        assert(signals==1 && s_show_all && s_ready_new && wg_disp.retry);
        count=pixels=fail_at=0;must_wait=true;
        game_present();verify();
        assert(!wg_disp.retry && pixels==(unsigned)s_area*s_area);
    }
    start(true,dual);publish();
    fail_at=1;game_present();fail_at=2;game_present();
    assert(signals==1 && wg_disp.failures==2 && s_show_all && wg_disp.retry);
    fail_at=0;game_present();verify();
}
int main(int argc,char **argv)
{
    unsigned groups=0;
    for(unsigned k=0;k<65536;k++) {normal[k]=k;grid_map[k]=(k>>1)&0x7bef;}
    for(int n=0;n<argc;n++) {
        if(n) {
            FILE *f=fopen(argv[n],"rb");
            assert(f && fread(picture,1,sizeof picture,f)==sizeof picture);
            fclose(f);
        } else {
            for(int y=0;y<128;y++) for(int x=0;x<128;x++)
                picture[y][x]=(uint16_t)(x*3637+y*1591+30);
        }
        for (s_size_q=12;s_size_q<=15;s_size_q++) {
            for(int f=0;f<4;f++) for(int dual=0;dual<2;dual++) {
                s_lcd_fx=(f==3);fx_enabled=f!=0;s_pixel_filter=f%3;s_filter_strength=1+f%3;
                run(dual);groups++;
            }
        }
    }
    free(wg_lines);
    printf("%u groups passed: launch, staged frames, partial rectangles, memory fallback, wake, retry and bounded failure\n",groups);
}
