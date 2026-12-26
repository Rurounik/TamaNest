/* P's accessories share the S1C33 tasks, clock, audio and ESP-NOW link.
 * Keep their additional RAM and LCD entirely local to a running accessory.
 * Only the core writes the guest frame. Publication and panel consumption
 * use different buffers, even when a new DMA arrives midway through a blit. */
typedef uint16_t PsFrame[TC_PS_H][TC_PS_W];
static TcPsState *ps_saved;
static PsFrame *ps_ready, *ps_shown, *ps_shot;
static bool ps_pending;
static bool s_designer_english=true;
static volatile int ps_cursor;
static int ps_prev, ps_contact;
static int64_t ps_next, ps_press_end;
static uint8_t ps_pulse;

static void ps_release(void)
{
    heap_caps_free(tc_ps_state); tc_ps_state=NULL;
    heap_caps_free(ps_saved); ps_saved=NULL;
    heap_caps_free(ps_ready); ps_ready=NULL;
    heap_caps_free(ps_shown); ps_shown=NULL;
    heap_caps_free(ps_shot); ps_shot=NULL;
    ps_pending=false;
}

static bool ps_allocate(void)
{
    tc_ps_state=heap_caps_malloc(sizeof *tc_ps_state,MALLOC_CAP_SPIRAM);
    ps_saved=heap_caps_malloc(sizeof *ps_saved,MALLOC_CAP_SPIRAM);
    ps_ready=heap_caps_calloc(1,sizeof *ps_ready,MALLOC_CAP_SPIRAM);
    ps_shown=heap_caps_calloc(1,sizeof *ps_shown,MALLOC_CAP_SPIRAM);
    if (tc_ps_state && ps_saved && ps_ready && ps_shown) return true;
    ps_release();
    return false;
}

static void ps_publish(void) /* s_ready_mtx held, or before starting either task */
{
    memcpy(ps_ready,tc_ps_state->frame,sizeof *ps_ready);
    if (s_designer_english && s_emu->dev.ps_unit==TC_PS_DESIGNER)
        tc_pd_overlay(*ps_ready);
    ps_pending=true;
    s_ready_t=esp_timer_get_time();
    s_ready_new=true;
    s_ready_big=false;
}

static void ps_reset_keys(void)
{
    ps_prev=ps_cursor=ps_pulse=0;
    ps_contact=-1; /* require release on returning from a menu */
    ps_next=ps_press_end=0;
}

typedef struct { int x,y,w,h; } PsViewport;
static PsViewport ps_viewport(void)
{
    int w=s_area;
#if CONFIG_TAMANEST_BOARD_LCD154
    if (s_sharp) w=TC_PS_W*2; /* one physical pixel per source pixel */
#endif
    const int h=((w*TC_PS_H/TC_PS_W)+1)&~1;
    return (PsViewport){(SCR_W-w)/2,(SCR_H-h)/2,w,h};
}

static void ps_select(int key)
{
    if (ps_cursor==key) return;
    xSemaphoreTake(s_ready_mtx,portMAX_DELAY);
    ps_cursor=key;
    s_show_all=true;
    xSemaphoreGive(s_ready_mtx);
    if (s_present_on && !s_vlcd_direct) xSemaphoreGive(s_present_req);
}

static uint8_t ps_buttons(int64_t now, uint8_t keys, bool wake)
{
    const bool designer=s_emu->dev.ps_unit==TC_PS_DESIGNER;
    const bool dark=!s_emu->lcd.disp_on || !s_emu->lcd.sleep_out;
    int x=0,y=0, tap=0;
    bool down=touch_panel(&x,&y);
    if (!down) ps_contact=0;
    else if (!ps_contact) {
        const PsViewport v=ps_viewport();
        ps_contact=-1;
        if (s_shotbar_on && y>=sb_y()-24) { /* the screenshot bar owns this touch */ }
        else if (!designer) ps_contact=x<SCR_W/3 ? 1 : x<2*SCR_W/3 ? 2 : 4;
        else if (dark || y<v.y) ps_contact=13;
        else if (x>=v.x && x<v.x+v.w && y<v.y+v.h)
            ps_contact=1+4*((y-v.y)*3/v.h)+(x-v.x)*4/v.w;
        if (ps_contact>0) tap=ps_contact;
    }
    if (!designer) return keys | (ps_contact>0 ? ps_contact : 0) | (wake ? 1 : 0);
    /* Designer has a dedicated home key and twelve touch positions.
     * A cycles an outline, B presses it. Without a cursor B presses HOME.
     * Release C for back, so a long C only opens the Nest menu. */
    const int edge=keys&~ps_prev;
    if (wake || (dark && (keys || tap))) {
        if (tap || edge || wake) tap=13;
        ps_select(0);
    } else if (tap) {
        ps_select(0);
    } else if ((edge&1) || ((keys&1) && now>=ps_next)) {
        ps_select(ps_cursor%12+1);
        ps_next=now+((edge&1)?450000:190000);
    } else if (edge&2) {
        tap=ps_cursor ? ps_cursor : 13;
        ps_select(0);
    } else if ((ps_prev&4) && !(keys&4)) {
        if (!ps_cursor) tap=12;
        ps_select(0);
    }
    ps_prev=keys;
    if (tap) {
        ps_pulse=(uint8_t)tap;
        ps_press_end=now+(tap==13 ? 100000 : 36000);
    }
    return now<ps_press_end ? ps_pulse : 0;
}

static void ps_present(void)
{
    const PsViewport v=ps_viewport();
    int lo=TC_PS_H, hi=0;
    xSemaphoreTake(s_ready_mtx,portMAX_DELAY);
    const int cursor=ps_cursor;
    const bool all=s_show_all;
    s_show_all=false;
    s_ready_new=false;
    if (ps_pending) {
        if (!all) {
            for (int y=0;y<TC_PS_H;y++) {
                if (!memcmp((*ps_shown)[y],(*ps_ready)[y],sizeof (*ps_ready)[y])) continue;
                if (y<lo) lo=y;
                hi=y+1;
            }
        }
        PsFrame *old=ps_shown; ps_shown=ps_ready; ps_ready=old;
        ps_pending=false;
    }
    xSemaphoreGive(s_ready_mtx);
    if (!all && lo>=hi) return;
    /* Keep the square border outside s_area. Clear its unused inner bands
     * on a full redraw. Only send the changed scanlines on later frames. */
    const int x0=all?s_ax:v.x, x1=all?s_ax+s_area:v.x+v.w;
    const int y0=all?s_ax:((v.y+lo*v.h/TC_PS_H)&~1);
    const int y1=all?s_ax+s_area:((v.y+(hi*v.h+TC_PS_H-1)/TC_PS_H+1)&~1);
    const int width=x1-x0, rows=(STRIP_BYTES/(width*2))&~1;
    s_pr_rows+=(uint32_t)(y1-y0);
    const bool fx=colour_fx_on() && s_col_lut && s_grid_lut;
    const int filter=s_pixel_filter;
    static EXT_RAM_BSS_ATTR uint16_t line[SCR_W], shaded[SCR_W];
    static EXT_RAM_BSS_ATTR uint8_t sx[SCR_W], edge[SCR_W];
    static int last_w;
    if (v.w!=last_w) {
        for (int i=0;i<v.w;i++) {
            sx[i]=i*TC_PS_W/v.w;
            edge[i]=(i+1)*TC_PS_W/v.w!=sx[i];
        }
        last_w=v.w;
    }
    const int cx=v.x+((cursor?cursor-1:0)%4)*v.w/4;
    const int cy=v.y+((cursor?cursor-1:0)/4)*v.h/3;
    const int cw=v.w/4, ch=v.h/3;
    bool ok=true;
    int built=-1;
#if CONFIG_TAMANEST_BOARD_LCD154
    bsp_r02_frame_begin();
#else
    const bool dual=s_strip2!=NULL;
    int flip=0;
#endif
    for (int y=y0;y<y1;y+=rows) {
        int end=y+rows<y1 ? y+rows : y1;
        uint16_t *buf=s_strip;
#if !CONFIG_TAMANEST_BOARD_LCD154
        if (dual && flip) buf=s_strip2;
#endif
        for (int yy=y;yy<end;yy++) {
            uint16_t *dst=buf+(yy-y)*width;
            int py=yy-v.y;
            if (all || py<0 || py>=v.h) memset(dst,0,width*2);
            if ((unsigned)py>=(unsigned)v.h) continue;
            int sy=py*TC_PS_H/v.h;
            if (sy!=built) {
                const uint16_t *src=(*ps_shown)[sy];
                for (int i=0;i<v.w;i++) {
                    const uint16_t p=src[sx[i]];
                    uint16_t c=fx?s_col_lut[p]:p;
                    uint16_t a=c,b=c;
                    if (filter==1) {
                        if (edge[i] || !i || edge[i-1])
                            a=b=r02_lcd_mask(c,!edge[i],0,1,s_filter_strength);
                    } else if (filter==2) {
                        a=r02_lcd_mask(c,edge[i],0,2,s_filter_strength);
                        b=r02_lcd_mask(c,edge[i],1,2,s_filter_strength);
                    }
#if !CONFIG_TAMANEST_BOARD_LCD154
                    else if (fx && s_lcd_fx==FX_GRID) {
                        b=s_grid_lut[p]; if (edge[i]) a=b;
                    }
#endif
                    line[i]=__builtin_bswap16(a);
                    shaded[i]=__builtin_bswap16(b);
                }
                built=sy;
            }
            memcpy(dst+(v.x-x0),(py+1)*TC_PS_H/v.h!=sy ? shaded : line,v.w*2);
            if (cursor && yy>=cy && yy<cy+ch) {
                for (int x=cx;x<cx+cw;x++) {
                    int d=x-cx,dy=yy-cy;
                    if (cw-1-d<d) d=cw-1-d;
                    if (ch-1-dy<dy) dy=ch-1-dy;
                    if (dy<d) d=dy;
                    if (d<5) dst[x-x0]=d<2 ? 0 : __builtin_bswap16(0xffe0u);
                }
            }
        }
        shotbar_overlay(x0,x1,y,end,buf);
        int64_t t=esp_timer_get_time();
#if CONFIG_TAMANEST_BOARD_LCD154
        bsp_r02_frame_stage(x0,y,x1,end,buf);
#else
        ok=esp_lv_adapter_dummy_draw_blit(s_disp,x0,y,x1,end,buf,!dual)==ESP_OK;
        if (!ok) break;
        flip^=1;
#endif
        s_sm_blit_us+=(uint32_t)(esp_timer_get_time()-t);
        s_sm_strips++; s_sm_px+=(uint32_t)(width*(end-y));
    }
#if CONFIG_TAMANEST_BOARD_LCD154
    ok=bsp_r02_frame_end(x0,y0,x1,y1,s_sharp && !filter);
#else
    if (dual && panel_cmd(0x00)!=ESP_OK) ok=false;
#endif
    if (!ok) { s_show_all=true; s_ready_new=true; }
}
