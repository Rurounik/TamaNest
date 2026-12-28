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
static uint16_t s_strip[STRIP_BYTES/2],panel[480*480],reference[512*512];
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
static uint16_t second[STRIP_BYTES/2],wide[36*384],*dc_extra;
static unsigned sends,split_posts;
// A send can return before the peripheral consumed the buffer.
// Hold the pointer and a reference copy until the explicit completion.
// Touching the previous buffer, using it twice or handing off the
// mailbox before completion must fail this test.
static int sent_bottom,inject_error,inject_fence,hold;
static const uint16_t *queued;
static uint16_t pristine[36*384];
static int qx,qy,qw,qh;
static bool track_rows;
static unsigned ui_bits,early_returns,spi_fences;
static int panel_cmd(int cmd) {
    assert(!cmd);
    if(queued) {
        if(hold)return 1;
        if(inject_fence && --inject_fence==0)return 1;
        assert(!memcmp(queued,pristine,qw*qh*2));
        send_rect(qx,qy,qw,qh,queued);
        queued=NULL;
    }
    return ESP_OK;
}
static void *bsp_display_get_io(void) {return &queued;}
static int esp_lcd_panel_io_tx_param(void *io,int cmd,const void *param,size_t size) {
    assert(io==&queued && cmd==-1 && !param && !size);
    ++spi_fences;
    return panel_cmd(0);
}
static int esp_lv_adapter_dummy_draw_blit(int display,int x,int y,int r,int b,
                                          const uint16_t *data,bool wait) {
    assert(!display && !((x|y|r|b)&1));
    assert(!queued);
    assert((r-x)*(b-y)<=(data==wide?36*384:STRIP_BYTES/2));
    if(data==s_strip+STRIP_BYTES/4) {
        assert(!dc_extra && (r-x)*(b-y)<=STRIP_BYTES/4);
        ++split_posts;
    } else assert(data==s_strip || data==dc_extra);
    if(track_rows) {
        assert(y>=sent_bottom);
        sent_bottom=b;
    }
    if(inject_error && --inject_error==0)return 1;
    ++sends;
    if(wait && !(ui_bits&1))send_rect(x,y,r-x,b-y,data);
    else {
        // A stale bit looks like COLOR_DONE to a blocking 0.6.4 caller.
        // The simulated DMA still owns the pointer on return.
        if(wait){ui_bits&=~1u;++early_returns;}
        qx=x;qy=y;qw=r-x;qh=b-y;
        queued=data;
        memcpy(pristine,data,qw*qh*2);
    }
    return ESP_OK;
}
#endif
static inline void dv_strip_input(void) {}
#include "digivice_smooth.inc"

typedef struct {const uint16_t *base;int stride,w,h;} ColourFrame;
#if !CONFIG_TAMANEST_BOARD_LCD154
static inline uint32_t dc_pair(uint16_t a,uint16_t b) {
    return __builtin_bswap16(a)|((uint32_t)__builtin_bswap16(b)<<16);
}
static void dc_expand(uint16_t *dst,const uint16_t *src,int count) {
    assert(!(count&1));
    int z=dc_zoom;
    for(int y=0;y<z;y++)for(int x=0;x<count*z;x++)
        *dst++=__builtin_bswap16(dc_tint(src[x/z]));
}
#endif
static bool colour_flush(const ColourFrame *f,const DcRegion *r,unsigned n) {
    (void)f;(void)r;(void)n;assert(false);return false;
}
#include "digivice_panel.inc"
#if !CONFIG_TAMANEST_BOARD_LCD154
static void check_matrix(void) {
    static uint16_t raw[128*128];
    static DvPalette cache;
    dv_palette=&cache;dc_zoom=3;dc_effect=FX_MATRIX;
    const ColourFrame frame={raw,128,128,128};
    const DcRegion full={0,0,128,128};
    // Sweep RGB565, including hash collisions and repeated rows.
    for(unsigned pass=0;pass<6;++pass) {
        dc_extra=pass&1?second:NULL;
        for(unsigned i=0;i<128*128;++i)raw[i]=pass<4?(uint16_t)(i+pass*16384):(i&31);
        assert(dv_flush(&frame,&full,1) && !queued);
        for(int y=0;y<384;++y)for(int x=0;x<384;++x) {
            DcCell cell=dc_cell(raw[y/3*128+x/3],3,FX_MATRIX);
            uint16_t pixel=y%3==2?(x%3==2?cell.d:cell.c):(x%3==2?cell.b:cell.a);
            assert(panel[(48+y)*480+x+48]==__builtin_bswap16(pixel));
        }
    }
    dc_extra=NULL;dv_palette=NULL;dc_effect=FX_OFF;
}
static void check_ui_wake(void) {
    // Negative control for the old wait. An unrelated UI wake can
    // outlive a change of scene and end that wait before the SPI bus.
    dc_extra=NULL;ui_bits=1;
    assert(esp_lv_adapter_dummy_draw_blit(0,0,0,48,24,s_strip,true)==ESP_OK);
    assert(queued==s_strip && !ui_bits && early_returns==1);
    assert(esp_lcd_panel_io_tx_param(bsp_display_get_io(),-1,NULL,0)==ESP_OK);

    // Clock: a 16x8 patch followed by 48x10 and 60x6. Reusing a buffer
    // early copies the next rectangle with the wrong line stride.
    static uint16_t pixels[DV_SIDE*DV_SIDE];
    const ColourFrame image={pixels,128,128,128};
    const DcRegion regions[]={{96,14,104,18},{12,18,100,20},{12,20,28,28},
        {52,40,100,50},{12,60,72,66},{12,70,20,74},{44,78,72,90}};
    for(unsigned i=0;i<128*128;i++)pixels[i]=(uint16_t)(i+1);
    dc_zoom=3;dc_lcd=0;dc_effect=FX_OFF;
    for(int mode=0;mode<3;mode++) {
        dc_extra=mode==0?NULL:mode==1?second:wide;
        dv_extra_bytes=mode==2?DV_WIDE_STRIP:STRIP_BYTES;
        unsigned before=spi_fences;
        ui_bits=0x10001;
        memset(panel,0,sizeof panel);
        assert(dv_flush(&image,regions,7));
        assert(!queued && !dv_tx_pending && ui_bits==0x10001 && early_returns==1);
        assert(spi_fences==before+7);
        for(int k=0;k<7;k++) {
            DcRegion a=regions[k];
            for(int y=3*a.t;y<3*a.b;y++)for(int x=3*a.l;x<3*a.r;x++)
                assert(panel[(48+y)*480+48+x]==__builtin_bswap16(pixels[(y/3)*128+x/3]));
        }
    }
    // The sole buffer cannot be rewritten, even by the fallback, when
    // a fence fails persistently. Leave a UI notification pending.
    dc_extra=NULL;dv_extra_bytes=STRIP_BYTES;hold=1;
    assert(!dv_flush(&image,regions,7));
    assert(queued==s_strip && dv_tx_pending);
    pixels[14*128+96]^=123;
    assert(!dv_flush(&image,regions,7));
    assert(queued==s_strip && !memcmp(queued,pristine,qw*qh*2));
    hold=0;
    assert(dv_flush(&image,regions,7) && !queued && !dv_tx_pending);
    dc_lcd=1;
    assert(early_returns==1 && ui_bits==0x10001);
}
#endif
static DvTween m;
static void check(unsigned phase,DcRegion area) {
    int z=dc_zoom,w=z*DV_SIDE;
    assert(dv_send_pose(&m,phase,&area,1));
    // Clamp the expected view independently from the DMA code.
    if(z==4) {
        if(area.l<4)area.l=4;
        if(area.t<4)area.t=4;
        if(area.r>124)area.r=124;
        if(area.b>124)area.b=124;
    }
    DvPose pose;
    dv_pose(&pose,&m,phase,z);
    // Slow, independent point sampling through all layers at every pixel.
    for(int y=z*area.t;y<z*area.b;y++)for(int x=z*area.l;x<z*area.r;x++) {
        int sx=x,sy=y;
        if(m.selector) {
            sx=16+(3*(x/z)+1)/4;
            sy=16+(3*(y/z)+1)/4;
        }
        int cell=m.selector?sy*DV_SIDE+sx:(y/z)*DV_SIDE+x/z;
        uint16_t v=m.base[cell];
        for(unsigned i=0;i<m.count;i++) {
            const DvPart *a=m.parts+i;
            int u=sx-pose.x[i],t=sy-pose.y[i],scale=m.selector?1:z;
            if(u<0 || t<0 || u>=a->w*scale || t>=a->h*scale || m.depth[cell]>=a->order)continue;
            uint16_t c=m.texels[a->start+(t/scale)*a->w+u/scale];
            if(c!=DV_CLEAR)v=c;
        }
        DcCell c=dc_cell(v,z,z==1?FX_OFF:dc_effect);
        const int split=z==4 && dc_effect!=FX_GRID?2:z-1;
        reference[y*w+x]=y%z>=split?(x%z>=split?c.d:c.c):(x%z>=split?c.b:c.a);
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
static void check_transfer(int z) {
    static uint16_t pixels[128*128],shown[128*128];
    const ColourFrame f={pixels,128,128,128};
    dc_zoom=z;dc_lcd=0;dc_effect=FX_OFF;
    const DcRegion full={0,0,128,128};
    const DcRegion invalid={0,0,0,128};
    for(int i=0;i<128*128;i++)pixels[i]=(uint16_t)(i*65521u);
    assert(!dv_flush(&f,&invalid,1));
    assert(!dv_send_pose(&m,1,&invalid,1));
    for(unsigned pass=0;pass<3;pass++) {
#if !CONFIG_TAMANEST_BOARD_LCD154
        dc_extra=pass==0?NULL:pass==1?second:wide;
        dv_extra_bytes=pass==2?DV_WIDE_STRIP:STRIP_BYTES;
        sends=split_posts=0;sent_bottom=0;track_rows=true;
#endif
        memset(panel,0,sizeof panel);
        assert(dv_flush(&f,&full,1));
#if !CONFIG_TAMANEST_BOARD_LCD154
        assert(!queued);
        assert(sends==(z==4?(pass==2?24:pass==1?40:80):(pass==2?16:pass==1?24:48)));
        assert(split_posts==(pass==0?sends/2:0));
#endif
        memcpy(shown,pixels,sizeof shown);
        for(int seq=0;seq<75;seq++) {
            // Narrow card, slightly off-centre text, closing wipes and a full flash.
            for(int y=0;y<128;y++) {
                int span=seq%8?1+(seq+17*y)%57:64;
                for(int x=64-span;x<64+span;x++)
                    pixels[y*128+x]^=(uint16_t)(y*303u+seq);
            }
            DvBands bands;
            unsigned used=dv_capture(shown,pixels,&bands,NULL);
            DcRegion a[DV_WINDOWS],b[DV_WINDOWS];
            unsigned n=dv_group_ark(&bands,used,a),old=dv_group(&bands,used,b);
            int before=0,after=0;
            for(unsigned j=0;j<old;j++)before+=dc_area(b[j])+DC_WINDOW_COST;
            for(unsigned j=0;j<n;j++)after+=dc_area(a[j])+DC_WINDOW_COST;
            assert(n && n<=DV_WINDOWS && after<=before);
#if !CONFIG_TAMANEST_BOARD_LCD154
            sent_bottom=0;
#endif
            assert(dv_flush(&f,a,n));
#if !CONFIG_TAMANEST_BOARD_LCD154
            assert(!queued);
#endif
            int step=1+CONFIG_TAMANEST_BOARD_LCD154;
            int pad=(480-128*z)/2,cut=z==4?16:0;
            for(int y=cut;y<128*z-cut;y+=step)for(int x=cut;x<128*z-cut;x+=step) {
                unsigned i=y/z*128+x/z;
                uint16_t c=pixels[i];
#if CONFIG_TAMANEST_BOARD_LCD154
                unsigned k=(y+1)/z*128+x/z;
                unsigned offset=(x+1)/z-x/z;
                c=dc_lcd_mean(dc_lcd_pack(c)+dc_lcd_pack(pixels[i+offset])+
                              dc_lcd_pack(pixels[k])+dc_lcd_pack(pixels[k+offset]));
#endif
                assert(panel[((y+pad)/step)*480+(x+pad)/step]==__builtin_bswap16(c));
            }
        }
    }
}
int main(void) {
#if !CONFIG_TAMANEST_BOARD_LCD154
    dv_ark_panel=true;
    check_matrix();
    check_ui_wake();
#endif
    check_damage();
    srand(30);
    for(int i=0;i<DV_SIDE*DV_SIDE;i++){m.base[i]=rand();m.depth[i]=rand()%7;}
    for(int i=0;i<192;i++) {
        dc_zoom=1+i%4;dc_effect=(i/4)%4;
#if !CONFIG_TAMANEST_BOARD_LCD154
        dc_extra=i&16?second:NULL;
#endif
        m.selector=(i&32)!=0;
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
    for(unsigned i=0;i<64;i++)m.rows[i]=(1u<<(i%32));
    dv_project_rows(&m);
    for(unsigned y=0;y<128;y++)for(unsigned x=0;x<128;x++) {
        unsigned sy=16+(3*y+1)/4,sx=16+(3*x+1)/4;
        if((sy/2)%32==sx/4)assert(m.rows[y/2]&(1u<<(x/4)));
    }
    check_transfer(3);
    check_transfer(4);
#if !CONFIG_TAMANEST_BOARD_LCD154
    // A persistent error must leave the pending buffer untouched.
    // Recovery also covers a new frame posted while the old one failed.
    track_rows=false;
    {
        const ColourFrame im={m.base,128,128,128};
        const DcRegion whole={0,0,128,128};
        dc_zoom=3;dc_extra=second;dv_extra_bytes=STRIP_BYTES;
        hold=1;
        for(int k=0;k<3;k++) {
            assert(!dv_flush(&im,&whole,1));
            assert(queued && !memcmp(pristine,queued,qw*qh*2));
            m.base[0]^=0x31;
        }
        hold=0;
        assert(dv_flush(&im,&whole,1) && !queued);
        assert(panel[48*480+48]==__builtin_bswap16(m.base[0]));
    }
    // The optional strip can be borrowed by ESP-NOW or released on
    // exit. Simulate leaving with the final transfer still outstanding.
    {
        dc_extra=malloc(STRIP_BYTES);
        assert(dc_extra);
        memset(dc_extra,0x62,STRIP_BYTES);
        assert(dv_blit(true,0,0,32,8,dc_extra));
        hold=1;
        assert(!dv_drain() && queued==dc_extra);
        dv_release_panel();
        assert(!dc_extra && queued==dv_held_strip);
        assert(!dv_reclaim_panel() && queued==dv_held_strip);
        hold=0;
        assert(dv_reclaim_panel() && !queued && !dv_held_strip);
        assert(panel[0]==0x6262 && panel[7*480+31]==0x6262);
    }
    // Every transfer failure, including a transient final fence failure,
    // must complete the picture by retrying from the top with one strip.
    track_rows=false;
    const ColourFrame f={m.base,128,128,128};
    const DcRegion all={0,0,128,128};
    for(int z=1;z<=4;z++)for(int mode=0;mode<3;mode++) {
        dc_zoom=z;dc_lcd=1;
        dc_extra=mode==0?NULL:mode==1?second:wide;
        dv_extra_bytes=mode==2?DV_WIDE_STRIP:STRIP_BYTES;
        sends=0;
        assert(dv_flush(&f,&all,1) && !queued);
        unsigned slots=sends;
        for(unsigned k=0;k<=slots*2u;k++) {
            memset(panel,0,sizeof panel);
            dv_extra_bytes=mode==2?DV_WIDE_STRIP:STRIP_BYTES;
            inject_error=k<=slots?k:0;
            inject_fence=k>slots?k-slots:0;
            assert(dv_flush(&f,&all,1) && !queued);
            assert(!inject_error && !inject_fence);
            int origin=(480-128*z)/2,start=z==4?0:origin;
            for(int y=start;y<480-start;y++)for(int x=start;x<480-start;x++) {
                int i=(y-origin)/z*128+(x-origin)/z;
                assert(panel[480*y+x]==__builtin_bswap16(dc_tint(m.base[i])));
            }
        }
    }
    assert(early_returns==1 && ui_bits==0x10001);
#endif
    const DcRegion border[]={{0,0,4,128},{124,0,128,128},{0,0,128,4},{0,124,128,128}};
    DcRegion clipped[4];
    assert(!dv_crop(clipped,border,4));
    for(unsigned i=0;i<4;i++)check(1,border[i]);
    return 0;
}
