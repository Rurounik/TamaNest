// SPDX-License-Identifier: GPL-3.0-or-later
// Native frames and the exact ending pose share the 3x and 4x paths.
// Only the UI touches these buffers. Each Digivice on AMOLED uses the same
// strip ownership for every scale, including colour-filtered images.

#if CONFIG_TAMANEST_BOARD_LCD154
static void dv_lcd_4x(const void *ctx,uint16_t *out,int left,int top,int width,int rows)
{
    dv_strip_input();
    const uint16_t *image=ctx;
    for(int j=0;j<rows;j++) {
        if(j && ((top+j)&1)) {
            memcpy(out,out-width,width*sizeof(*out));
            out+=width;
            continue;
        }
        const uint16_t *src=image+(DV_INSET+(top+j)/2)*DV_SIDE+DV_INSET+left/2;
        for(int i=0;i<width;i+=2) {
            uint16_t c=__builtin_bswap16(*src++);
            *out++=c;*out++=c;
        }
    }
}
static void dv_lcd_3x(const void *ctx,uint16_t *out,int left,int top,int width,int rows)
{
    dv_strip_input();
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
static bool dv_send_integer(const uint16_t *image,const DcRegion *areas,unsigned count)
{
    const int z=dc_zoom,x=(SCR_W-z*DV_SIDE)/4,y=(SCR_H-z*DV_SIDE)/4;
    bsp_lcd_rect_t rect[DV_WINDOWS];
    for(unsigned i=0;i<count;i++) {
        DcRegion a=areas[i];
        rect[i]=(bsp_lcd_rect_t){x+z*a.l/2,y+z*a.t/2,x+z*a.r/2,y+z*a.b/2};
    }
    return bsp_lcd_present_strips(rect,count,z==4?dv_lcd_4x:dv_lcd_3x,image);
}
#else
// CO5300. An optional larger first DMA transfer covers the card header.
// 36 + 12 physical rows cover exactly 16 guest rows with no split texels.
// The UI owns the byte count and resets it when ESP-NOW borrows the strip.
enum { DV_WIDE_STRIP=36*3*DV_SIDE*2 };
static unsigned dv_extra_bytes=STRIP_BYTES;
static bool dv_send_rows(const uint16_t *image,const DcRegion *areas,unsigned count,bool dual)
{
    const int z=dc_zoom,x=(SCR_W-z*DV_SIDE)/2,y=(SCR_H-z*DV_SIDE)/2;
    const bool wide=dual && dv_extra_bytes>=DV_WIDE_STRIP;
    const bool plain=z>=3 && dc_effect==FX_OFF && !dc_lut && !dc_lcd && dc_sat==100;
    if(!dv_drain())return false;
    bool flip=wide;
    for(unsigned i=0;i<count;i++) {
        const DcRegion a=areas[i];
        const int width=z*(a.r-a.l);
        for(int t=z*a.t;t<z*a.b;) {
            const int bytes=flip && wide?DV_WIDE_STRIP:STRIP_BYTES;
            int rows=(bytes/(2*width))&~1;
            if(z==4)rows&=~3;
            else if(z==3 && (wide || !plain))rows-=rows%6;
            int end=t+rows<z*a.b?t+rows:z*a.b;
            uint16_t *strip=flip?dc_extra:s_strip;
            for(int v=t;v<end;) {
                uint16_t *dst=strip+(v-t)*width;
                if(!plain) {
                    // dc_expand writes z complete physical rows. Even source
                    // widths and the row rounding above keep each group whole.
                    const uint16_t *src=image+(v/z)*DV_SIDE+a.l;
                    if(v>t && !memcmp(src,src-DV_SIDE,(a.r-a.l)*sizeof(*src)))
                        memcpy(dst,dst-width*z,width*z*sizeof(*dst));
                    else dc_expand(dst,src,a.r-a.l);
                    v+=z;
                    continue;
                }
                const uint16_t *src=image+(z==4?v/4:v/3)*DV_SIDE+a.l;
                DcWord *p=(DcWord *)(void *)dst;
                if(z==4)for(int k=0;k<a.r-a.l;k++,p+=2) {
                    p[0]=p[1]=dc_pair(src[k],src[k]);
                } else for(int k=0;k<a.r-a.l;k+=2,p+=3) {
                    uint16_t l=src[k],r=src[k+1];
                    p[0]=dc_pair(l,l);p[1]=dc_pair(l,r);p[2]=dc_pair(r,r);
                }
                int repeat=z==4?4:3-v%3;
                if(v+repeat>end)repeat=end-v;
                if(repeat>1)memcpy(dst+width,dst,width*sizeof(*dst));
                if(repeat>2)memcpy(dst+2*width,dst,width*sizeof(*dst));
                if(repeat>3)memcpy(dst+3*width,dst,width*sizeof(*dst));
                v+=repeat;
            }
            if(!dv_blit(dual,x+z*a.l,y+t,x+z*a.r,y+end,strip))return false;
            t=end;
            if(dual)flip=!flip;
            dv_strip_input();
        }
    }
    return dv_drain();
}
#endif

static bool dv_colour_flush(const ColourFrame *frame,const DcRegion *areas,unsigned count)
{
    if(dc_zoom!=4)return colour_flush(frame,areas,count);
    // The colour renderer retries with its entire input rectangle. Supply
    // a 120x120 view, retaining the original 128-pixel source stride.
    const ColourFrame visible={frame->base+DV_INSET*(frame->stride+1),frame->stride,DV_VIEW,DV_VIEW};
    DcRegion rect[DV_WINDOWS];
    for(unsigned i=0;i<count;i++) {
        DcRegion a=areas[i];
        rect[i]=(DcRegion){a.l-DV_INSET,a.t-DV_INSET,a.r-DV_INSET,a.b-DV_INSET};
    }
    return colour_flush(&visible,rect,count);
}

static bool dv_flush(const ColourFrame *frame,const DcRegion *areas,unsigned count)
{
    if(!frame || !frame->base || !areas || !count || count>DV_WINDOWS ||
       dc_zoom<1 || dc_zoom>4 || frame->stride!=DV_SIDE || frame->w!=DV_SIDE || frame->h!=DV_SIDE)return false;
    for(unsigned i=0;i<count;i++) {
        const DcRegion a=areas[i];
        if(a.r>DV_SIDE || a.b>DV_SIDE || a.l>=a.r || a.t>=a.b || ((a.l|a.r)&3) || ((a.t|a.b)&1))
            return false;
    }
    DcRegion clipped[DV_WINDOWS];
    if(dc_zoom==4) {
        count=dv_crop(clipped,areas,count);
        if(!count)return true;
        areas=clipped;
    }
#if !CONFIG_TAMANEST_BOARD_LCD154
    if(!dv_ark_panel && (dc_zoom<3 || dc_effect!=FX_OFF || dc_lut || dc_lcd || dc_sat!=100))
        return dv_colour_flush(frame,areas,count);
    if(dv_send_rows(frame->base,areas,count,dc_extra!=NULL))return true;
    dv_extra_bytes=STRIP_BYTES;
#else
    if(dc_zoom<3 || dc_effect!=FX_OFF || dc_lut || dc_lcd || dc_sat!=100)
        return dv_colour_flush(frame,areas,count);
    if(dv_send_integer(frame->base,areas,count))return true;
#endif
    // The preceding strips may already be on the panel. Redraw the
    // entire native image, retaining the standard DMA recovery path.
    const int pad=dc_zoom==4?DV_INSET:0;
    const DcRegion full={pad,pad,DV_SIDE-pad,DV_SIDE-pad};
#if !CONFIG_TAMANEST_BOARD_LCD154
    if(dv_ark_panel)return dv_send_rows(frame->base,&full,1,false);
#endif
    return dv_colour_flush(frame,&full,1);
}
