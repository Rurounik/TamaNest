// SPDX-License-Identifier: GPL-3.0-or-later
// Native frames and the exact ending pose share this common 3x path.
// Only the UI touches these buffers. All other scales, display effects
// and colour profiles use the standard colour renderer.

#if CONFIG_TAMANEST_BOARD_LCD154
static void dv_lcd_3x(const void *ctx,uint16_t *out,int left,int top,int width,int rows)
{
    const uint16_t *image=ctx;
    int x=(left-(SCR_W-3*DV_SIDE)/4)/3*2;
    int y=top-(SCR_H-3*DV_SIDE)/4;
    // Each 2x2 group produces a physical 3x3 block. Keep the same
    // four-sample RGB565 rounding as dc_lcd_odd, even at a strip break.
    for(int j=0;j<rows;j++,y++) {
        const uint16_t *a=image+(2*(y/3)+(y%3==2))*DV_SIDE+x;
        if(y%3==1) {
            for(int i=0;i<width;i+=3,a+=2) {
                uint32_t l=dc_lcd_pack(a[0])+dc_lcd_pack(a[DV_SIDE]);
                uint32_t r=dc_lcd_pack(a[1])+dc_lcd_pack(a[DV_SIDE+1]);
                *out++=__builtin_bswap16(dc_lcd_mean(2*l));
                *out++=__builtin_bswap16(dc_lcd_mean(l+r));
                *out++=__builtin_bswap16(dc_lcd_mean(2*r));
            }
        } else {
            for(int i=0;i<width;i+=3,a+=2) {
                uint16_t l=a[0],r=a[1];
                *out++=__builtin_bswap16(l);
                *out++=__builtin_bswap16(dc_lcd_mean(2*(dc_lcd_pack(l)+dc_lcd_pack(r))));
                *out++=__builtin_bswap16(r);
            }
        }
    }
}
static bool dv_send_3x(const uint16_t *image,const DcRegion *areas,unsigned count)
{
    const int x=(SCR_W-3*DV_SIDE)/4,y=(SCR_H-3*DV_SIDE)/4;
    bsp_lcd_rect_t rect[DV_WINDOWS];
    for(unsigned i=0;i<count;i++) {
        DcRegion a=areas[i];
        rect[i]=(bsp_lcd_rect_t){x+3*a.l/2,y+3*a.t/2,x+3*a.r/2,y+3*a.b/2};
    }
    return bsp_lcd_present_strips(rect,count,dv_lcd_3x,image);
}
#else
static bool dv_send_3x(const uint16_t *image,const DcRegion *areas,unsigned count)
{
    const int x=(SCR_W-3*DV_SIDE)/2,y=(SCR_H-3*DV_SIDE)/2;
    bool flip=false;
    for(unsigned i=0;i<count;i++) {
        const DcRegion a=areas[i];
        const int width=3*(a.r-a.l);
        // Count physical lines so a 384-pixel row fills all 16 lines
        // of a 12 KiB buffer. A boundary can fall inside a tripled row.
        int rows=(STRIP_BYTES/(2*width))&~1;
        for(int t=3*a.t;t<3*a.b;t+=rows) {
            int end=t+rows<3*a.b?t+rows:3*a.b;
            uint16_t *strip=flip?dc_extra:s_strip;
            for(int v=t;v<end;) {
                uint16_t *dst=strip+(v-t)*width;
                const uint16_t *src=image+(v/3)*DV_SIDE+a.l;
                DcWord *p=(DcWord *)(void *)dst;
                for(int k=0;k<a.r-a.l;k+=2,p+=3) {
                    uint16_t l=src[k],r=src[k+1];
                    p[0]=dc_pair(l,l);p[1]=dc_pair(l,r);p[2]=dc_pair(r,r);
                }
                int repeat=3-v%3;
                if(v+repeat>end)repeat=end-v;
                if(repeat>1)memcpy(dst+width,dst,width*sizeof(*dst));
                if(repeat>2)memcpy(dst+2*width,dst,width*sizeof(*dst));
                v+=repeat;
            }
            if(esp_lv_adapter_dummy_draw_blit(s_disp,x+3*a.l,y+t,x+3*a.r,y+end,strip,!dc_extra)!=ESP_OK) {
                if(dc_extra)panel_cmd(0x00);
                return false;
            }
            if(dc_extra)flip=!flip;
        }
    }
    return !dc_extra || panel_cmd(0x00)==ESP_OK;
}
#endif

static bool dv_flush(const ColourFrame *frame,const DcRegion *areas,unsigned count)
{
    if(dc_zoom!=3 || dc_effect!=FX_OFF || dc_lut || dc_lcd || dc_sat!=100)
        return colour_flush(frame,areas,count);
    if(dv_send_3x(frame->base,areas,count))return true;
    // The preceding strips may already be on the panel. Redraw the
    // entire native image, retaining the standard DMA recovery path.
    const DcRegion full={0,0,DV_SIDE,DV_SIDE};
    return colour_flush(frame,&full,1);
}
