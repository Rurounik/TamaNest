"""Host-only tests of actual port source and adapter; no ROMs or device required."""
from pathlib import Path
import json,re,subprocess,tempfile,unittest,hashlib
ROOT=Path(__file__).resolve().parents[1]
MAIN=ROOT/'main'
PROVIDER=MAIN/'our_classics'
BSP=ROOT/'bsp/esp32_s3_touch_amoled_2_16/esp32_s3_touch_amoled_2_16.c'
class PortTests(unittest.TestCase):
    def test_provider_exclusive(self):
        cm=(MAIN/'CMakeLists.txt').read_text()
        s=(MAIN/'main.c').read_text()
        self.assertFalse((MAIN/'classic').exists())
        self.assertFalse((MAIN/'classic_game.c').exists())
        self.assertNotRegex(cm,r'"classic(?:/|_game\.c)')
        self.assertIn('our_classics/sources.cmake',cm)
        self.assertEqual(s.count('our_classics_menu(); continue;'),1)
        self.assertNotRegex(s,r'\bs_cls\s*=\s*true')
        self.assertNotRegex(s,r'#include\s+"classic/')
        self.assertIn('#if TN_OUR_CLASSICS',(PROVIDER/'classic_runtime.inc').read_text())
    def test_mode_sources_pinned(self):
        spec=json.loads((ROOT/'SOURCE_AUDIT.json').read_text())
        for name,digest in spec['wavie_nonclassic_sha256'].items():
            self.assertEqual(hashlib.sha256((ROOT/name).read_bytes()).hexdigest(),digest,name)
        friends=spec['r26_diginow2_4']
        def verify_provider(path,digest):
            key=path.relative_to(ROOT).as_posix()
            if key in friends['adapted_from_sha256']:
                self.assertEqual(friends['adapted_from_sha256'][key],digest,key)
                digest=friends['changed_and_new_sha256'][key]
            self.assertEqual(hashlib.sha256(path.read_bytes()).hexdigest(),digest,key)
        for name,digest in spec['r45_unchanged_provider_sha256'].items():
            verify_provider(PROVIDER/name,digest)
        fix=spec['r02_render_transport_fix']
        verify_provider(ROOT/fix['file'],fix['r02_sha256'])
    def test_compatibility_headers(self):
        src='''
#include "classic_game.h"
#include "retired_friends_api.h"
#include "retired_pet_api.h"
#include <assert.h>
int main(void) {
    assert(!cls_open(0,0));assert(!cls_known_size(16384));
    assert(cls_identify(0,0)==0);assert(!fl_on());assert(!clp_feed(0,0,0,0,0));
    return 0;
}'''
        self.compile_run(src)
    def compile_run(self,src):
        with tempfile.TemporaryDirectory() as td:
            p=Path(td);(p/'test.c').write_text(src)
            subprocess.run(['gcc','-std=c11','-Wall','-Wextra','-Werror','-I',str(MAIN),'-I',str(PROVIDER),str(p/'test.c'),'-o',str(p/'test')],check=True)
            subprocess.run([str(p/'test')],check=True)
    def test_classic_blit_board_selection(self):
        source=(PROVIDER/'classic_6502.inc').read_text()
        function=source[source.index('static bool cx_blit('):source.index('typedef struct {cx_session *g;const cx_frame *f;} cx_draw_ctx;')]
        mocks=r'''
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#define ESP_OK 0
#define STRIP_BYTES 12288
#define PP_LCD_TOP 30
typedef struct {int game;unsigned draw_rects,draw_pixels;} cx_session;
typedef struct {unsigned color;} cx_frame;
static uint16_t s_strip[STRIP_BYTES/2];
static void *s_disp=(void*)1;
static int direct_calls,stage_calls,begin_calls,end_calls,next_y,fail_at,fail_end;
static int expected_x0,expected_x1,expected_y0,expected_y1;
static unsigned expected_color;
static int pp_row(int y){return y/2;}
static unsigned color(int x,int y,unsigned c){return (x+240*y+c)&0xffff;}
static void cx_line(cx_session *g,const cx_frame *f,uint16_t *o,int x0,int x1,int y){
    if(g->game==6 && y>PP_LCD_TOP && pp_row(y)==pp_row(y-1))y--;
    for(int x=x0;x<x1;x++){*o++=color(x,y,f->color);*o++=color(x,y,f->color);}
}
static void check_strip(int x0,int y0,int x1,int y1,const uint16_t *src){
    assert(src==s_strip);
    assert(x0==expected_x0 && x1==expected_x1 && y0==next_y && y1<=expected_y1);
    assert(!(y0&1) && !(y1&1) && y1>y0);
    assert((x1-x0)*(y1-y0)*2<=STRIP_BYTES);
    for(int y=y0;y<y1;y++) for(int x=x0;x<x1;x++){
        assert(src[(y-y0)*(x1-x0)+x-x0]==color(x/2,y/2,expected_color));
    }
    next_y=y1;
}
static int esp_lv_adapter_dummy_draw_blit(void *d,int x0,int y0,int x1,int y1,const uint16_t *src,bool wait){
    assert(d==s_disp && wait);
    direct_calls++;
    if(fail_at && direct_calls==fail_at)return -1;
    check_strip(x0,y0,x1,y1,src);return ESP_OK;
}
#if CONFIG_TAMANEST_BOARD_LCD154
static bool cx_splb(int game){return game==0||game==8;}
static void bsp_r02_frame_begin(void){begin_calls++;}
static void bsp_r02_frame_stage(int x0,int y0,int x1,int y1,const uint16_t *src){
    assert(begin_calls==1);stage_calls++;check_strip(x0,y0,x1,y1,src);
}
static bool bsp_r02_frame_end(int x0,int y0,int x1,int y1,bool native){
    assert(begin_calls==1 && stage_calls && x0==expected_x0 && x1==expected_x1 && y0==expected_y0 && y1==expected_y1 && next_y==y1 && native);
    end_calls++;return !fail_end;
}
#endif
static void setup(int x0,int y0,int x1,int y1){
    expected_x0=2*x0;expected_x1=2*x1;expected_y0=2*y0;expected_y1=2*y1;next_y=expected_y0;
    direct_calls=stage_calls=begin_calls=end_calls=fail_at=fail_end=0;
}
'''
        test=r'''
int main(void){
    cx_frame f={1234};expected_color=f.color;
    for(int game=0;game<=8;game++){
        if(game==6)continue; /* separate Pokémon mini row optimization */
        cx_session g={game,0,0};
        setup(0,0,240,240);
        assert(cx_blit(&g,&f,0,0,240,240));
        assert(next_y==480 && g.draw_rects==1 && g.draw_pixels==57600);
#if CONFIG_TAMANEST_BOARD_LCD154
        if(game==0||game==8)assert(begin_calls==1 && end_calls==1 && stage_calls==40 && direct_calls==0);
        else
#endif
        assert(begin_calls==0 && end_calls==0 && stage_calls==0 && direct_calls==40);
        setup(15,21,19,24);
        assert(cx_blit(&g,&f,15,21,19,24));
        assert(next_y==48 && g.draw_rects==2 && g.draw_pixels==57612);
        assert(!cx_blit(&g,&f,0,0,0,10));
        assert(!cx_blit(&g,&f,-1,0,240,240));
        assert(!cx_blit(&g,&f,0,0,241,240));
        assert(!cx_blit(&g,&f,0,12,240,12));
        assert(g.draw_rects==2 && g.draw_pixels==57612);
    }
    cx_session g={1,0,0};
    setup(0,0,240,240);fail_at=2;
    assert(!cx_blit(&g,&f,0,0,240,240));
    assert(direct_calls==2 && g.draw_rects==0 && g.draw_pixels==0);
    g.game=0;setup(0,0,240,240);
#if CONFIG_TAMANEST_BOARD_LCD154
    fail_end=1;
    assert(!cx_blit(&g,&f,0,0,240,240));
    assert(end_calls==1);
#else
    fail_at=2;
    assert(!cx_blit(&g,&f,0,0,240,240));
    assert(direct_calls==2);
#endif
    assert(g.draw_rects==0 && g.draw_pixels==0);
    return 0;
}
'''
        for board in ('', '#define CONFIG_TAMANEST_BOARD_LCD154 1\n'):
            with self.subTest(board=board or 'AMOLED'):
                self.compile_run(board+mocks+function+test)
    def test_touch_render(self):
        source=BSP.read_text()
        function=source[source.index('bool bsp_vintage_touch_point('):source.index('\nlv_indev_t *bsp_display_get_input_dev(void)')]
        src='''
#include <stdbool.h>
#include <stdint.h>
#include <assert.h>
#include "classic_input.h"
#include "classic_render.h"
#include "classic_dpower_input.h"
#include "pmmini_layout.h"
#define ESP_OK 0
#define BSP_LCD_H_RES 480
#define BSP_LCD_V_RES 480
typedef struct {uint16_t x,y;} esp_lcd_touch_point_data_t;
static void *tp=(void*)1;
static uint16_t mockx,mocky;
static uint8_t count=1;
static int error_read=0,error_get=0;
static int esp_lcd_touch_read_data(void *p){assert(p);return error_read;}
static int esp_lcd_touch_get_data(void *p,esp_lcd_touch_point_data_t *point,uint8_t *n,uint8_t max){assert(p&&max==1);point->x=mockx;point->y=mocky;*n=count;return error_get;}
'''+function+'''
int main(void){
  int x,y;
  for(int a=0;a<480;a++)for(int b=0;b<480;b++){
    mockx=a;mocky=b;assert(bsp_vintage_touch_point(&x,&y));assert(x==a/2&&y==b/2);
    for(int k=0;k<4;k++){int xx=x,yy=y;cl_touch_orient(k,&xx,&yy);assert(xx>=0&&xx<240&&yy>=0&&yy<240);}
  }
  mockx=480;assert(!bsp_vintage_touch_point(&x,&y));
  mockx=0;count=0;assert(!bsp_vintage_touch_point(&x,&y));count=1;
  error_read=1;assert(!bsp_vintage_touch_point(&x,&y));error_read=0;
  error_get=1;assert(!bsp_vintage_touch_point(&x,&y));error_get=0;
  assert(!bsp_vintage_touch_point(0,&y));tp=0;assert(!bsp_vintage_touch_point(&x,&y));
  assert(!cl_pal_custom_valid);
  assert(cl_wire(0xf800)==0x00f8);
  assert(cl_yas_touch(40,20)==0x80&&cl_yas_touch(220,200)==4);
  assert(dp_touch_mask(1,120)==DP_LEFT&&pmm_touch(239,120)==PMM_RIGHT);
  assert(pmm_x0((pmm_view){0})==0&&pmm_y0((pmm_view){0})==80);
  static uint8_t frame[96*64];
  static uint16_t pal[256],edge[256],buf[482];
  for (int i=0;i<4;i++) for(int y=0;y<480;y++){
    buf[0]=0xaaaa;buf[481]=0xbbbb;
    pmm_render_row(buf+1,frame,y,pmm_view_decode(i),pal,edge,0);
    assert(buf[0]==0xaaaa&&buf[481]==0xbbbb);
  }
  return 0;
}'''
        self.compile_run(src)
if __name__=='__main__':unittest.main(verbosity=2)
