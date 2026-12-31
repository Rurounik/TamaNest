# SPDX-License-Identifier: GPL-3.0-or-later
"""Check the Wavie LCD Wi-Fi keyboard using the BSP reader and real input loop.

Feed simulated CST816S registers into tp_read for all four orientations.
No private credentials, saves, toolchain or attached hardware are required.
"""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[2]
ui = (root / "main/main.c").read_text()
driver = (root / "bsp/esp32_s3_touch_lcd_1_54/esp32_s3_touch_lcd_1_54.c").read_text()

def section(code, first, after):
    start = code.index(first)
    return code[start:code.index(after, start)]

stubs = r"""
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#define IC_KSHIFT "\x86"
#define IC_KSPACE "\x87"
#define IC_KDEL "\x88"
#define IC_KEYE "\x89"
enum { SCR_W=480,SCR_H=480,VL=160,PW=240, OR_TOP, OR_BOTTOM, OR_LEFT, OR_RIGHT,
 BSP_LCD_TOUCH_RST=44, LV_INDEV_STATE_RELEASED=0,LV_INDEV_STATE_PRESSED=1,I2C_ADDR_BIT_LEN_7=7,ESP_OK=0 };
typedef int lv_indev_t;
typedef struct {int x,y;}lv_point_t;
typedef struct {lv_point_t point;int state;}lv_indev_data_t;
typedef void *i2c_master_dev_handle_t;
typedef struct{int dev_addr_length,device_address,scl_speed_hz;}i2c_device_config_t;
static int bsp_i2c_get_handle(void){return 1234;}
static int i2c_master_bus_add_device(int h,i2c_device_config_t *c,i2c_master_dev_handle_t *p){
 assert(h==1234 && c->device_address==21);*p=(void*)44;return 0;
}
static int64_t s_ui_poke,now;
static bool s_touch_game,tracking,gpio,offline;
static lv_indev_data_t last;
static int s_flip;
static int r_x,r_y;
static int i2c_master_transmit_receive(i2c_master_dev_handle_t d,uint8_t*reg,int a,uint8_t*buf,int n,int timeout){
 assert(d==(void*)44 && *reg==1 && a==1 && n==6);
 if(offline)return -1;
 memset(buf,0,6);
 if(r_x>=0){buf[1]=1;buf[3]=r_x;buf[5]=r_y;}
 return ESP_OK;
}
#define ESP_LOGI(...) ((void)0)
#define pdMS_TO_TICKS(t) (t)
static void vTaskDelay(int t){now+=1000*t;}
static void gpio_set_level(int pin,int level){assert(pin==BSP_LCD_TOUCH_RST);gpio=!!level;}
static void lv_indev_enable(lv_indev_t *i,bool on){assert(i && gpio);tracking=on;}
static int64_t esp_timer_get_time(void){return now;}
static void bsp_display_lock(int t){}
static void bsp_display_unlock(void){}
static int lv_indev_get_state(lv_indev_t*dev);
static void lv_indev_get_point(lv_indev_t*dev,lv_point_t*p){*p=last.point;}
static char shown[32];static bool observed[2];
static void vlcd_text(int x,int y,const char *p,int color){
 if(x==8&&y==44){
  snprintf(shown,sizeof shown,"%s",p);
  if(!strcmp(shown,"aB1@_"))observed[0]=true;
  if(!strcmp(shown,"***@_"))observed[1]=true;
 }
}
static int vlcd_text_small(int x,int y,const char *s,int c,bool m){return 5*strlen(s);}
#define vlcd_rect(...) ((void)0)
#define vlcd_frame(...) ((void)0)
#define vlcd_title(...) ((void)0)
#define vlcd_clear(...) ((void)0)
#define vlcd_clock() ((void)0)
#define vlcd_battery() ((void)0)
#define vlcd_present() ((void)0)
static uint8_t s_keys;
static uint8_t keys_poll(void);

"""
checks = r"""
typedef struct{int key;uint8_t button;} Event;
static Event actions[500];
static unsigned count,idx;
static bool script;
static void add(int k,int b){assert(count<500);actions[count++]=(Event){k,b};}
static void tap(int k){add(k,0);add(k,0);add(-1,0);}
static void push(int btn){add(-1,btn);add(-1,0);}
static void init(bool secret){
 script=true;s_kb_secret=secret;observed[0]=observed[1]=false;
 count=idx=0;s_keys=0;
 assert(!gpio&&!tracking);
}
static int lv_indev_get_state(lv_indev_t *d){
 assert(d&&tracking&&gpio);
 if(script){
   assert(idx<count);
   int k=actions[idx].key;
   int x=15+30*(k%7)+15,y=84+30*(k/7)+(k<28?15:12);
   if(s_flip==OR_BOTTOM){x=239-x;y=239-y;}
   else if(s_flip==OR_LEFT){int t=x;x=239-y;y=t;}
   else if(s_flip==OR_RIGHT){int t=y;y=239-x;x=t;}
   r_x=k<0?-1:x;r_y=y;
 }
 tp_read(d,&last);
 return last.state;
}
static uint8_t keys_poll(void){
 assert(script&&idx<count);
 uint8_t before=s_keys;
 s_keys=actions[idx++].button;
 return s_keys&~before;
}
static void entry(bool expect,const char *result,size_t max){
 char buf[64]={0};
 assert(text_entry("WiFi","mock",buf,max)==expect);
 assert(!strcmp(buf,result));
 assert(!gpio&&!tracking);
 script=false;
}
int main(void){
 lv_indev_t dev=1;s_indev=&dev;
 unsigned points=0;
 for(int rot=OR_TOP;rot<=OR_RIGHT;rot++){
  s_flip=rot;keyboard_touch(true);
  for(int y=0;y<240;y++)for(int x=0;x<240;x++){
   r_x=x;r_y=y;
   int a,b;assert(touch_point(&a,&b));
   int rx=rot==OR_BOTTOM?239-x:rot==OR_LEFT?y:rot==OR_RIGHT?239-y:x;
   int ry=rot==OR_BOTTOM?239-y:rot==OR_LEFT?239-x:rot==OR_RIGHT?x:y;
   int k=rx<15||rx>=225||ry<84||ry>=228?-1:(ry-84)/30*7+(rx-15)/30;
   assert(kb_hit(a,b)==k);points++;
  }
  keyboard_touch(false);
  init(true);
  tap(0);tap(28);tap(1);tap(29);tap(0);tap(11);tap(33);tap(33);
  tap(30);tap(1);tap(31);tap(32);tap(34);entry(true,"aB1@,",64);
  assert(observed[0]&&observed[1]);
  init(false);tap(33);tap(1);tap(31);tap(2);tap(34);entry(true,"b c",33);
  init(true);tap(1);push(4);push(4);entry(false,"",64);
  init(true);tap(0);tap(1);tap(2);tap(34);entry(true,"ab",3);
  init(true);add(1,0);add(2,0);add(2,0);add(-1,0);add(1,0);add(-1,0);tap(34);entry(true,"cb",64);
  init(true);offline=true;push(1);push(2);push(4);push(4);entry(false,"",64);offline=false;
  init(true);s_indev=NULL;push(4);entry(false,"",64);s_indev=&dev;
 }
#if CONFIG_TAMANEST_BOARD_LCD154
 assert(!s_touch_keyboard);
 touch_enable(true);assert(!tracking);
 s_touch_game=true;touch_enable(true);keyboard_touch(true);keyboard_touch(false);
 assert(tracking&&gpio && !s_touch_keyboard);touch_enable(false);s_touch_game=false;
#endif
 printf("OK %u screen coordinates, 28 keyboard cases, lcd=%d\n",points,CONFIG_TAMANEST_BOARD_LCD154);
}
"""
with tempfile.TemporaryDirectory() as directory:
    src = Path(directory, "keyboard.c")
    exe = Path(directory, "keyboard")
    src.write_text(stubs +
                   section(driver, "static lv_indev_t *s_indev;", "static lv_display_t *s_disp;") +
                   section(ui, "static lv_indev_t *s_touch;", "/* Test a network and keep it") +
                   checks)
    for lcd in (1, 0):
        subprocess.run(["cc", "-O1", "-std=c17", f"-DCONFIG_TAMANEST_BOARD_LCD154={lcd}",
                        str(src), "-o", str(exe)], check=True)
        subprocess.run([str(exe)], check=True)
