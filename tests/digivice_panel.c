// SPDX-License-Identifier: GPL-3.0-or-later
// Host check for the actual panel strips with a mock sink. No ROM needed.
// cc -std=gnu17 -O2 -DCONFIG_TAMANEST_BOARD_LCD154=0 -Imain -Icomponents/dmc tests/digivice_panel.c -o /tmp/panel && /tmp/panel
// Repeat with CONFIG_TAMANEST_BOARD_LCD154=1 for the LCD downsampler.
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include "digivice_smooth.h"
#include "digivice_damage.h"

enum { SCR_W=480,SCR_H=480,STRIP_BYTES=12288,FX_OFF=0,FX_GRID,FX_MATRIX,FX_STRIPES };
static uint16_t s_strip[STRIP_BYTES/2],panel[480*480],reference[384*384];
static int dc_zoom,dc_effect,dc_sat=100,dc_lcd=1;
static const uint16_t *dc_lut;
typedef struct { uint16_t a,b,c,d; } DcCell;
static uint16_t dc_tint(uint16_t p) {return p^0x1ae5;}
static DcCell dc_cell(uint16_t raw,int z,int fx) {
    (void)z;
    uint16_t p=dc_tint(raw);
    return (DcCell){p,p^(fx?7:0),p^((fx && fx!=FX_STRIPES)?0xf0:0),
        p^(fx==FX_STRIPES?7:fx?0x77:0)};
}

static void send_rect(int x,int y,int w,int h,const uint16_t *pixels) {
    assert(w>0 && h>0 && x>=0 && y>=0 && x+w<=480 && y+h<=480);
    for(int j=0;j<h;j++)memcpy(panel+(y+j)*480+x,pixels+j*w,w*2);
}
#if CONFIG_TAMANEST_BOARD_LCD154
typedef struct { int x,y,r,b; } bsp_lcd_rect_t;
static uint32_t dc_lcd_pack(uint16_t p) {
    return (p&0xf81fu)|((uint32_t)(p&0x07e0u)<<16);
}
static uint16_t dc_lcd_mean(uint32_t sum) {
    uint32_t v=(sum+0x00401002u)>>2;
    return (v&0xf81fu)|((v>>16)&0x07e0u);
}
static bool bsp_lcd_present_strips(const bsp_lcd_rect_t *rect,unsigned n,
        void (*fill)(const void *,uint16_t *,int,int,int,int),const void *ctx) {
    uint16_t scratch[240*13];
    for(unsigned k=0;k<n;k++) {
        const bsp_lcd_rect_t a=rect[k];
        assert(a.r<=240 && a.b<=240 && !((a.r-a.x)&1));
        for(int t=a.y;t<a.b;t+=13) {
            int h=a.b-t>13?13:a.b-t;
            fill(ctx,scratch,a.x,t,a.r-a.x,h);
            send_rect(a.x,t,a.r-a.x,h,scratch);
        }
    }
    return true;
}
#else
enum { ESP_OK=0,s_disp=0 };
static uint16_t second[STRIP_BYTES/2],*dc_extra;
static int panel_cmd(int cmd) {assert(!cmd);return ESP_OK;}
static int esp_lv_adapter_dummy_draw_blit(int display,int x,int y,int r,int b,
                                          const uint16_t *data,bool wait) {
    assert(!display && !((x|y|r|b)&1) && wait==!dc_extra);
    send_rect(x,y,r-x,b-y,data);
    return ESP_OK;
}
#endif
#include "digivice_smooth.inc"

static DvTween m;
static void check(unsigned phase,DcRegion area) {
    int z=dc_zoom,w=z*DV_SIDE;
    assert(dv_send_pose(&m,phase,&area,1));
    DvPose pose;
    dv_pose(&pose,&m,phase,z);
    // Slow, independent point sampling through all layers at every pixel.
    for(int y=z*area.t;y<z*area.b;y++)for(int x=z*area.l;x<z*area.r;x++) {
        int cell=(y/z)*DV_SIDE+x/z;
        uint16_t v=m.base[cell];
        for(unsigned i=0;i<m.count;i++) {
            const DvPart *a=m.parts+i;
            int u=x-pose.x[i],t=y-pose.y[i];
            if(u<0 || t<0 || u>=a->w*z || t>=a->h*z || m.depth[cell]>=a->order)continue;
            uint16_t c=m.texels[a->start+(t/z)*a->w+u/z];
            if(c!=DV_CLEAR)v=c;
        }
        DcCell c=dc_cell(v,z,z==1?FX_OFF:dc_effect);
        reference[y*w+x]=y%z==z-1?(x%z==z-1?c.d:c.c):(x%z==z-1?c.b:c.a);
    }
    int step=1+CONFIG_TAMANEST_BOARD_LCD154,pad=(480-w)/(2*step);
    for(int y=z*area.t;y<z*area.b;y+=step)for(int x=z*area.l;x<z*area.r;x+=step) {
        int i=y*w+x;
        uint16_t c=reference[i];
#if CONFIG_TAMANEST_BOARD_LCD154
        c=dc_lcd_mean(dc_lcd_pack(c)+dc_lcd_pack(reference[i+1])+
                      dc_lcd_pack(reference[i+w])+dc_lcd_pack(reference[i+w+1]));
#endif
        assert(panel[(y/step+pad)*480+x/step+pad]==__builtin_bswap16(c));
    }
}
// The clipped scan and full fallback must produce the same rectangles.
// Include unchanged rows, last-column updates and skipped frames.
static void check_damage(void) {
    static uint16_t image[128*128],narrow[128*128],full[128*128];
    DcRegion a[DV_WINDOWS],b[DV_WINDOWS];
    bool skipped=false;
    srand(31);
    for(unsigned i=0;i<250;i++) {
        DvBounds bounds;
        memset(bounds.left,128,sizeof bounds.left);
        memset(bounds.right,0,sizeof bounds.right);
        for(unsigned j=0;j<i%70;j++) {
            int x=rand()%128,y=rand()%128;
            if(j==1)x=127;
            if(x<bounds.left[y])bounds.left[y]=x;
            if(x+1>bounds.right[y])bounds.right[y]=x+1;
            image[128*y+x]=(uint16_t)rand();
        }
        if(i%7==3) {skipped=true;continue;}
        unsigned n=dv_damage(narrow,image,a,skipped?NULL:&bounds);
        unsigned m=dv_damage(full,image,b,NULL);
        assert(n==m && n<=DV_WINDOWS);
        assert(!memcmp(narrow,image,sizeof image) && !memcmp(full,image,sizeof image));
        for(unsigned k=0;k<n;k++)
            assert(a[k].l==b[k].l && a[k].t==b[k].t && a[k].r==b[k].r && a[k].b==b[k].b);
        skipped=false;
    }
}
int main(void) {
    check_damage();
    srand(30);
    for(int i=0;i<DV_SIDE*DV_SIDE;i++){m.base[i]=rand();m.depth[i]=rand()%7;}
    for(int i=0;i<128;i++) {
        dc_zoom=1+i%3;dc_effect=i%4;
#if !CONFIG_TAMANEST_BOARD_LCD154
        dc_extra=i&4?second:NULL;
#endif
        m.count=8;
        for(unsigned j=0;j<m.count;j++) {
            unsigned off=j*1024;
            m.parts[j]=(DvPart){rand()%158-30,rand()%158-30,rand()%49-24,rand()%49-24,32,32,j+1,off};
            for(int y=0;y<32;y++) {
                int left=rand()%5,right=32-rand()%5;
                m.spans[off/8+y].left=left;m.spans[off/8+y].right=right;
                for(int x=0;x<32;x++)
                    m.texels[off+y*32+x]=(x<left || x>=right || rand()%5==0)?DV_CLEAR:rand();
            }
        }
        DcRegion area={4*(rand()%10),2*(rand()%22),128-4*(rand()%12),128-2*(rand()%20)};
        for(int phase=1;phase<=3;phase++)check(phase,area);
    }
    DcRegion areas[DV_WINDOWS],last={0,0,128,2};
    m.rows[63]=~0u;
    unsigned n=dv_windows(areas,&m,NULL,&last,1);
    assert(n && n<=DV_WINDOWS && areas[0].t==0 && areas[n-1].b==128);
    return 0;
}
