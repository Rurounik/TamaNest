// SPDX-License-Identifier: GPL-3.0-or-later
// UI side of the Digivice sprite compositor. An interval is split into
// thirds at panel resolution. UI code never accesses the guest, cartridge,
// audio, clock, or sensor to make intermediate pictures.
typedef struct {
    const DvTween *m;
    int16_t x[DV_PARTS],y[DV_PARTS];
    int z;
    uint32_t repeat[(DV_SIDE*3+31)/32];
} DvPose;

// Leave stack space for the panel driver on both displays. These rows
// refer to the virtual picture (up to 384 lines), including LCD scaling.
static inline void dv_new_row(DvPose *p,unsigned y)
{
    p->repeat[y>>5]&=~(UINT32_C(1)<<(y&31));
}
static inline bool dv_same_row(const DvPose *p,unsigned y)
{
    return (p->repeat[y>>5]>>(y&31))&1u;
}

static inline int dv_shift(int distance,int phase,int z)
{
    int n=distance*(3-phase)*z;
    return n>=0?(n+1)/3:-((-n+1)/3);
}

static void dv_pose(DvPose *p,const DvTween *m,int phase,int z)
{
    p->m=m;p->z=z;
    // Most camera pans have no vertical subpixel component. Reuse
    // already expanded rows unless a layer or LCD mask changes there.
    int height=DV_SIDE*z;
    memset(p->repeat,0xff,sizeof p->repeat);
    for(int y=0;y<height;y+=z) {
        dv_new_row(p,y);
        if(dc_effect!=FX_OFF && dc_effect!=FX_STRIPES)dv_new_row(p,y+z-1);
    }
    for(unsigned j=0;j<m->count;j++) {
        const DvPart *a=&m->parts[j];
        p->x[j]=a->x*z-dv_shift(a->dx,phase,z);
        int top=a->y*z-dv_shift(a->dy,phase,z);
        p->y[j]=top;
        if(top%z)for(int y=top;y<=top+a->h*z && y<height;y+=z)
            if(y>=0)dv_new_row(p,y);
    }
}

// Coordinates start at the game area. Input windows have 4x2 alignment.
// Moving images use a hard pixel edge. The LCD mask stays on the panel.
static inline __attribute__((always_inline)) void dv_subrow(const DvPose *p,uint16_t *out,int x,int y,int width,int z)
{
    int sy=y/z,first=x/z;
    const DvTween *m=p->m;
    const uint16_t *src=m->base+sy*DV_SIDE+first;
    const uint8_t *depth=m->depth+sy*DV_SIDE;
    for(int i=0;i<width;i+=z) {
        uint16_t raw=*src++;
        out[i]=raw;
        if(z>1)out[i+1]=raw;
        if(z==3)out[i+2]=raw;
    }
    for(unsigned j=0;j<m->count;j++) {
        const DvPart *a=&m->parts[j];
        int v=y-p->y[j],start=p->x[j]-x;
        if(v<0 || v>=a->h*z || start>=width || start+a->w*z<=0)continue;
        int row=v/z;
        const int slot=a->start/8+row;
        int col=m->spans[slot].left,limit=m->spans[slot].right;
        if(col==limit)continue;
        const uint16_t *line=m->texels+a->start+row*a->w;
        if(start+col*z<0)col=-start/z;
        int i=start+col*z;
        // The two ends of a scaled texel may have different foregrounds.
        int cell=(x+i+z)/z-1,split=z-((x+i+z)%z);
        // Only the two clipped edges need per-sample range checks.
        if(i<0 && col<limit) {
            uint16_t c=line[col++];
            if(c!=DV_CLEAR && depth[cell+1]<a->order) {
                out[0]=c;
                if(i+z==2)out[1]=c;
            }
            i+=z;++cell;
        }
        for(;col<limit && i<=width-z;col++,i+=z,cell++) {
            uint16_t c=line[col];
            if(c==DV_CLEAR)continue;
            if(depth[cell]<a->order)out[i]=c;
            if(z>1 && depth[cell+(split<=1)]<a->order)out[i+1]=c;
            if(z==3 && depth[cell+(split<=2)]<a->order)out[i+2]=c;
        }
        if(col<limit && i<width) {
            uint16_t c=line[col];
            if(c!=DV_CLEAR && depth[cell]<a->order) {
                out[i]=c;
                if(i+1<width)out[i+1]=c;
            }
        }
    }
    if(z==1 || dc_effect==FX_OFF) {
        if(dc_lut || dc_lcd || dc_sat!=100)
            for(int i=0;i<width;i++)out[i]=dc_tint(out[i]);
        return;
    }
    bool lower=(y-sy*z)==z-1;
    for(int i=0;i<width;i+=z) {
        uint16_t last=out[i];
        DcCell c=dc_cell(last,z,dc_effect);
        out[i]=lower?c.c:c.a;
        if(z==3) {
            if(out[i+1]!=last) {last=out[i+1];c=dc_cell(last,z,dc_effect);}
            out[i+1]=lower?c.c:c.a;
        }
        if(out[i+z-1]!=last)c=dc_cell(out[i+z-1],z,dc_effect);
        out[i+z-1]=lower?c.d:c.b;
    }
}

static inline void dv_row(const DvPose *p,uint16_t *out,int x,int y,int width)
{
    // Specialize the hot loop to avoid division per pixel on Xtensa.
    if(p->z==3)dv_subrow(p,out,x,y,width,3);
    else if(p->z==2)dv_subrow(p,out,x,y,width,2);
    else dv_subrow(p,out,x,y,width,1);
}

#if CONFIG_TAMANEST_BOARD_LCD154
static void dv_strip(const void *ctx,uint16_t *out,int x,int y,int width,int rows)
{
    const DvPose *p=ctx;
    x=2*(x-(SCR_W-DV_SIDE*p->z)/4);
    y=2*(y-(SCR_H-DV_SIDE*p->z)/4);
    // s_strip is the LCD UI's existing scratch space. The BSP owns both
    // physical SPI buffers. Blend exactly four virtual samples per pixel.
    uint16_t *top=s_strip,*bottom=s_strip+DV_SIDE*3;
    for(int j=0;j<rows;j++,y+=2) {
        if(!j || !dv_same_row(p,y))dv_row(p,top,x,y,width*2);
        if(dv_same_row(p,y+1)) {
            for(int i=0;i<width*2;i+=2) {
                uint32_t pair=dc_lcd_pack(top[i])+dc_lcd_pack(top[i+1]);
                *out++=__builtin_bswap16(dc_lcd_mean(2*pair));
            }
            continue;
        }
        dv_row(p,bottom,x,y+1,width*2);
        for(int i=0;i<width*2;i+=2) {
            uint32_t sum=dc_lcd_pack(top[i])+dc_lcd_pack(top[i+1])+
                         dc_lcd_pack(bottom[i])+dc_lcd_pack(bottom[i+1]);
            *out++=__builtin_bswap16(dc_lcd_mean(sum));
        }
        uint16_t *swap=top;top=bottom;bottom=swap;
    }
}
#endif

static bool dv_send_pose(const DvTween *m,int phase,const DcRegion *areas,unsigned count)
{
    DvPose pose;
    const int z=dc_zoom;
    dv_pose(&pose,m,phase,z);
#if CONFIG_TAMANEST_BOARD_LCD154
    const int x=(SCR_W-DV_SIDE*z)/4,y=(SCR_H-DV_SIDE*z)/4;
    bsp_lcd_rect_t rect[DV_WINDOWS];
    for(unsigned j=0;j<count;j++) {
        const DcRegion r=areas[j];
        rect[j]=(bsp_lcd_rect_t){x+r.l*z/2,y+r.t*z/2,x+r.r*z/2,y+r.b*z/2};
    }
    return bsp_lcd_present_strips(rect,count,dv_strip,&pose);
#else
    const int x=(SCR_W-DV_SIDE*z)/2,y=(SCR_H-DV_SIDE*z)/2;
    bool flip=false;
    for(unsigned j=0;j<count;j++) {
        const DcRegion a=areas[j];
        int w=(a.r-a.l)*z,rows=(STRIP_BYTES/(2*w))&~1;
        for(int t=a.t*z;t<a.b*z;t+=rows) {
            int end=t+rows<a.b*z?t+rows:a.b*z;
            uint16_t *strip=flip?dc_extra:s_strip;
            for(int v=t;v<end;v++) {
                uint16_t *row=strip+(v-t)*w;
                if(v!=t && dv_same_row(&pose,v)) {
                    memcpy(row,row-w,w*sizeof(*row));
                    continue;
                }
                dv_row(&pose,row,a.l*z,v,w);
                for(int i=0;i<w;i++)row[i]=__builtin_bswap16(row[i]);
            }
            if(esp_lv_adapter_dummy_draw_blit(s_disp,x+a.l*z,y+t,x+a.r*z,y+end,strip,!dc_extra)!=ESP_OK) {
                if(dc_extra)panel_cmd(0x00);
                return false;
            }
            if(dc_extra)flip=!flip;
        }
    }
    return !dc_extra || panel_cmd(0x00)==ESP_OK;
#endif
}

// Merge a swept sprite area, the native frame damage, and any superseded
// tween. Price short gaps against a new DMA window, using the board's cost.
static unsigned dv_windows(DcRegion *regions,const DvTween *m,const DvTween *previous,
                           const DcRegion *native,unsigned n)
{
    unsigned count=0;
    for(unsigned j=0;j<DV_SIDE/2;j++) {
        uint32_t mask=(m?m->rows[j]:0)|(previous?previous->rows[j]:0);
        for(unsigned i=0;i<n;i++)if(native[i].t<=2*j && native[i].b>2*j)
            mask|=(UINT32_MAX<<(native[i].l/4))&(UINT32_MAX>>((DV_SIDE-native[i].r)/4));
        if(!mask)continue;
        DcRegion cur={4*__builtin_ctz(mask),2*j,DV_SIDE-4*__builtin_clz(mask),2*j+2};
        if(count) {
            DcRegion *last=regions+count-1,wide=dc_union(*last,cur);
            if(count==DV_WINDOWS || dc_area(wide)<=dc_area(*last)+dc_area(cur)+DC_WINDOW_COST) {
                *last=wide;continue;
            }
        }
        regions[count++]=cur;
    }
    return count;
}
