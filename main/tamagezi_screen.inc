// SPDX-License-Identifier: GPL-3.0-or-later
/* Keep the ROM's 5:4 aspect on both panels. The LCD driver reduces the
 * virtual image by two. No full-size scaled framebuffer is needed. */
static void tgz_display_load(void)
{
    int32_t size=3,fx=FX_OFF,strength=1,sat=100,lcd=0;
    nvs_handle_t h;
    if (nvs_open("settings",NVS_READONLY,&h)==ESP_OK) {
        nvs_get_i32(h,"tgz_zoom",&size);
        nvs_get_i32(h,"tgz_fx",&fx);
        nvs_get_i32(h,"tgz_strength",&strength);
        nvs_get_i32(h,"tgz_sat",&sat);
        nvs_get_i32(h,"tgz_lcd",&lcd);
        nvs_close(h);
    }
    dc_zoom=size>=1 && size<=3 ? size : 3;
    dc_effect=fx>=FX_OFF && fx<=FX_STRIPES ? fx : FX_OFF;
    dc_strength=strength>=1 && strength<=3 ? strength : 1;
    dc_sat=sat>=50 && sat<=200 && !(sat%10) ? sat : 100;
    dc_lcd=lcd==1;
    dc_colours();
}

static bool tgz_gap(int x,int y)
{
    int l=(SCR_W-TGZ_W*dc_zoom)/2-4, t=(SCR_H-TGZ_H*dc_zoom)/2-4;
    return x>=l && x<SCR_W-l && y>=t && y<SCR_H-t;
}

/* EN bank $0B routines $4bf8/$4c75/$4cf2 use five steps of 51.
 * Tiny images are sampled directly from the cartridge's RGB444 tiles,
 * without embedding art or relying on opening the Status page first. */
static unsigned tgz_levels,tgz_drawn;
static void tgz_bars(void)
{
    if (!s_bars_on || dc_sb_on) { tgz_drawn=~0u; return; }
    unsigned v=tg_get(&tgz_levels);
    if (v==tgz_drawn) return;
    tgz_drawn=v;
    enum { W=112,H=20 };
    _Static_assert(W*H*2<=STRIP_BYTES,"Tamagezi bottom bar");
    const int y0=(SCR_H-(SCR_H-TGZ_H*dc_zoom)/4-H/2)&~1;
    for (unsigned group=0;group<3;group++) {
        int x0=24+160*group;
        static const unsigned tiles[]={0x245484,0x24593c,0x2456e0};
        unsigned at=tiles[group]+4;
        const uint8_t *data=tg.core->rom[at>>16]+(at&65535);
        for (int y=0;y<H;y++) for (int x=0;x<W;x++) {
            uint16_t c=shell_at(x0+x,y0+y);
            int sx=x%22;
            if (v && sx<20 && x<110) {
                int index=y*20+sx;
                const uint8_t *p=data+index+index/2;
                unsigned a=(index&1)?((p[0]&15)<<8)|p[1]:(p[0]<<4)|(p[1]>>4);
                if (a!=0xfff) {
                    if ((unsigned)(x/22)<((v>>(4*group))&7)) {
                        int r=a>>8,g=(a>>4)&15,b=a&15;
                        c=((r*2+(r>>3))<<11)|((g*4+(g>>2))<<5)|(b*2+(b>>3));
                    } else c=0x94b2;
                }
            }
            if (c || s_bezel_col) c=dc_shell_px(c,x0+x,y0+y);
            s_strip[y*W+x]=__builtin_bswap16(c);
        }
        esp_lv_adapter_dummy_draw_blit(s_disp,x0,y0,x0+W,y0+H,s_strip,true);
    }
}

static void tgz_border(void)
{
    int l=(SCR_W-TGZ_W*dc_zoom)/2,t=(SCR_H-TGZ_H*dc_zoom)/2;
    if (!s_shell_pic && !s_bezel_col) panel_fill_black(0,0,SCR_W,SCR_H);
    else {
        bezel_rect(0,0,SCR_W,t);
        bezel_rect(0,SCR_H-t,SCR_W,SCR_H);
        if (l) {
            bezel_rect(0,t,l,SCR_H-t);
            bezel_rect(SCR_W-l,t,SCR_W,SCR_H-t);
        }
    }
    if (clock_shown() || s_shot_show) game_clock_draw();
    battery_draw();
    tgz_drawn=~0u;
    if (dc_sb_on) dc_sb_draw();
    else tgz_bars();
}

static void tgz_preview(void)
{
    if (!tgz_view) return;
    tgz_border();
    const ColourFrame frame={tgz_view,TGZ_W,TGZ_W,TGZ_H};
    const DcRegion all={0,0,TGZ_W,TGZ_H};
    colour_flush(&frame,&all,1);
}

/* Coalesce adjacent pairs of rows. A small move no longer sends 160
 * columns to the panel. Four columns map to even LCD widths at every
 * zoom. Commit the shadow only after a successful DMA transaction. */
static bool tgz_draw(uint16_t *prev,const uint16_t *src,bool full)
{
    DcRegion a[DC_MAX_WINDOWS];
    unsigned count=0;
    if (!full) {
        for (int y=0;y<TGZ_H;y+=2) {
            const uint16_t *p=prev+y*TGZ_W,*q=src+y*TGZ_W;
            if (!memcmp(p,q,4*TGZ_W)) continue;
            int l=0,r=TGZ_W;
            while (l<r && p[l]==q[l] && p[l+TGZ_W]==q[l+TGZ_W]) l++;
            while (r>l && p[r-1]==q[r-1] && p[r-1+TGZ_W]==q[r-1+TGZ_W]) r--;
            l&=~3;
            r=(r+3)&~3;
            if (count) {
                DcRegion *last=&a[count-1];
                int x=l<last->l?l:last->l, end=r>last->r?r:last->r;
                int cost=(end-x)*(y+2-last->t)-(last->r-last->l)*(last->b-last->t)-2*(r-l);
                if (cost<=DC_WINDOW_COST) { last->l=x; last->r=end; last->b=y+2; continue; }
            }
            if (count==DC_MAX_WINDOWS) { full=true; break; }
            a[count++]=(DcRegion){l,y,r,y+2};
        }
    }
    if (full) { a[0]=(DcRegion){0,0,TGZ_W,TGZ_H}; count=1; }
    if (!count) return true;
    const ColourFrame frame={src,TGZ_W,TGZ_W,TGZ_H};
    if (!colour_flush(&frame,a,count)) return false;
    tg.transfers++;
    for (unsigned i=0;i<count;i++) {
        const DcRegion w=a[i];
        if (w.l==0 && w.r==TGZ_W)
            memcpy(prev+w.t*TGZ_W,src+w.t*TGZ_W,(w.b-w.t)*TGZ_W*2);
        else for (int y=w.t;y<w.b;y++) {
            int k=y*TGZ_W+w.l;
            memcpy(prev+k,src+k,(w.r-w.l)*2);
        }
    }
    return true;
}
