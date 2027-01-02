// SPDX-License-Identifier: GPL-3.0-or-later
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include <assert.h>
#define GRAM_W 128
#define STRIP_BYTES 12288
#define SCR_W 480
#define SCR_H 480
enum { FX_OFF,FX_GRID,FX_MATRIX,FX_STRIPES };
#define ESP_OK 0
#define ESP_LOGW(...)
#define s_disp 0
#define MALLOC_CAP_SPIRAM 0
#define heap_caps_malloc(n,m) malloc(n)
#define BSP_LCD_PHYS_H_RES 240
#define BSP_LCD_PHYS_V_RES 240
#include "dmc_damage.h"
static uint16_t s_ready[128][128],s_shown[128][128];
static uint16_t panel[480][480],*s_strip;
static int pending[4];
static const uint16_t *dma;
static uint16_t queued[STRIP_BYTES/2];
static unsigned blits;
static void done(void){
 if(!dma)return;
 unsigned left=pending[0],right=pending[2],top=pending[1],bottom=pending[3];
 assert(!memcmp(queued,dma,(right-left)*(bottom-top)*2));
 for(int y=top;y<bottom;++y)
  for(int x=left;x<right;x++)
   panel[y][x]=__builtin_bswap16(queued[(y-top)*(right-left)+x-left]);
 dma=NULL;
}
static int panel_cmd(int cmd){done();return 0;}
static int queue_pixels(int x0,int y0,int x1,int y1,const uint16_t*buf){
 assert(!dma);blits++;
 assert(x1>x0 && y1>y0 && x0>=0 && x1<=480 && y0>=0 && y1<=480);
 assert(((x0|x1|y0|y1)&1)==0);
 assert((x1-x0)*(y1-y0)*2<=STRIP_BYTES);
 dma=buf;pending[0]=x0;pending[1]=y0;pending[2]=x1;pending[3]=y1;
 memcpy(queued,buf,(x1-x0)*(y1-y0)*2);
 return 0;
}
// No implicit transfer completion here. Keep the DMA source live until
// a real drain. A new write to it before that point fails done().
typedef int esp_err_t;
enum { ESP_ERR_INVALID_STATE=-1, portMAX_DELAY=10000 };
static int s_io_mtx=1,panel_handle=1,io_handle=1,s_done_skip;
static int locked,fail_submit,fail_done;
static bool s_dmc_active=true;
static void xSemaphoreTakeRecursive(int m,int t){assert(m&&t&&!locked);locked=1;}
static void xSemaphoreGiveRecursive(int m){assert(m&&locked&&!dma&&!s_done_skip);locked=0;}
static int s_tx_param0(int io,int cmd,const void *data,size_t length){
    assert(locked && io && cmd==-1 && !data && !length);
    if(dma){
        assert(s_done_skip==1);
        done();s_done_skip--;
        if(fail_done){fail_done--;return -1;}
    }
    return ESP_OK;
}
static int esp_lcd_panel_draw_bitmap(int h,int x0,int y0,int x1,int y1,const void *pixels){
    assert(locked && h && !dma && s_done_skip==1 && pixels==s_strip);
    if(fail_submit){fail_submit--;return -1;}
    return queue_pixels(x0,y0,x1,y1,pixels);
}
static int esp_lv_adapter_dummy_draw_blit(int display,int l,int t,int r,int b,uint16_t *p,bool wait){
    assert(!s_dmc_active && !locked);
    done();
    int rc=queue_pixels(l,t,r,b,p);
    if(wait)done();
    return rc;
}
typedef struct {int l,t,r,b;} bsp_lcd_rect_t;
static bool bsp_lcd_present_strips(const bsp_lcd_rect_t *r,unsigned n,void (*render)(const void*,uint16_t*,int,int,int,int),const void* ctx){
 for(;n;n--,r++){
  assert(r->l>=0&&r->t>=0&&r->r<=240&&r->b<=240&&r->r>r->l&&r->b>r->t);
  for(int j=r->t;j<r->b;j+=13){
   int h=(j+13>r->b?r->b-j:13);
   int w=r->r-r->l;
   render(ctx,queued,r->l,j,w,h);blits++;
   for(int y=0;y<h;y++)for(int x=0;x<w;x++)panel[y+j][x+r->l]=__builtin_bswap16(queued[y*w+x]);
  }
 }
 return true;
}
#include "render.inc"
static uint16_t avg(uint16_t a,uint16_t b,uint16_t c,uint16_t d){
 uint16_t z=0;
 for(int k=0;k<16;k+=k==5?6:5){
  int m=k==5?63:31;
  int t=(((a>>k)&m)+((b>>k)&m)+((c>>k)&m)+((d>>k)&m)+2)/4;
  z|=t<<k;
 }
 return z;
}
static uint16_t pixel(int x,int y){
 int z=dc_zoom;
 return dc_border_px(s_ready[y/z][x/z],x,y);
}
static int frames,err;
static uint64_t px;
static int check(FILE*f,int cfg){
 uint16_t raw[96][96];
 int seq=0;
 while(fread(raw,1,sizeof(raw),f)==sizeof(raw)){
  for(int j=0;j<96;j++)memcpy(s_ready[j],raw[j],192);
  bool full=seq==0;
  DcDamage*dam=(DcDamage*)s_strip;
  memset(dam,0,sizeof *dam);
  DcRegion w[DC_MAX_WINDOWS]={{0,0,96,96}};
  unsigned n=1;
  if(dc_snapshot(dam,255,full)){
   if(!full){
    n=dc_windows(dam,w,dc_zoom);
#if !CONFIG_TAMANEST_BOARD_LCD154
    assert(n==1);
#endif
   }
   assert(dc_flush(w,n));
   assert(!locked && !dma && !s_done_skip);
  }
  int step=CONFIG_TAMANEST_BOARD_LCD154?2:1;
  int z=dc_zoom,off=(480-z*96)/(2*step);
  for(int y=0;y<z*96;y+=step){
   for(int x=0;x<z*96;x+=step){
    uint16_t got=panel[off+y/step][off+x/step], expected=pixel(x,y);
    if(step==2)expected=avg(expected,pixel(x+1,y),pixel(x,y+1),pixel(x+1,y+1));
    px++;
    if(got!=expected){
     if(err++<10)fprintf(stderr,"ERR %d zoom=%d fx=%d step=%d seq=%d at %d %d got %04x want %04x\n",cfg,z,dc_effect,step,seq,x,y,got,expected);
     if(err>20)return 1;
    }
   }
  }
  frames++;seq++;
 }
 return 0;
}
int main(void){
    s_strip=malloc(STRIP_BYTES);
    FILE *f=tmpfile();
    assert(f && s_strip);
    // The left and right marks move apart and vanish, then remain still.
    // A fresh update only changes two small groups of pixels.
    for(int i=0;i<14;i++){
        int k=i<12?i:11;
        for(int y=0;y<96;y++)for(int x=0;x<96;x++){
            unsigned c=(x*133+y*923+17)&65535;
            if(y>=24 && y<64 && x>=k*3 && x<k*3+26)c=0xf813;
            if(k<8 && y>=28 && y<48 && x>=64+2*k && x<72+2*k)c=0x00e0;
            if(x==93 && y==9 && k==9)c=0x1234;
            uint16_t value=(uint16_t)c;
            assert(fwrite(&value,2,1,f)==1);
        }
    }
    for(dc_zoom=1;dc_zoom<=5;dc_zoom++)
        for(dc_effect=FX_OFF;dc_effect<=FX_STRIPES;dc_effect++)
            for(int dual=0;dual<2;dual++){
                dc_extra=dual?malloc(STRIP_BYTES):NULL;
                dc_sat=dual?150:100;dc_lcd=dual>0;dc_strength=dc_zoom%3+1;dc_colours();
                rewind(f);assert(check(f,dual)==0);
                free(dc_extra);dc_extra=NULL;
            }
#if !CONFIG_TAMANEST_BOARD_LCD154
    // Retry the whole frame on a rejected rectangle or failed drain.
    dc_zoom=4;dc_effect=FX_MATRIX;
    fail_submit=1;rewind(f);assert(check(f,2)==0 && !fail_submit);
    fail_done=1;rewind(f);assert(check(f,3)==0 && !fail_done);
    const DcRegion small={0,0,8,6};
    fail_submit=2;
    assert(!dc_flush(&small,1) && !fail_submit && !locked && !dma && !s_done_skip);
    assert(dc_flush(&small,1));
    // The other user of colour_flush still has the adapter.
    s_dmc_active=false;
    dc_extra=malloc(STRIP_BYTES);assert(dc_extra);
    rewind(f);assert(check(f,4)==0);
    free(dc_extra);
#endif
    fclose(f);free(dc_lut);free(s_strip);
    printf("DMC %s frames=%d strips=%u pixels=%llu errors=%d\n",
           CONFIG_TAMANEST_BOARD_LCD154?"LCD":"AMOLED",frames,blits,(unsigned long long)px,err);
    return err!=0;
}
