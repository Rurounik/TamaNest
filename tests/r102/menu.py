# SPDX-License-Identifier: GPL-3.0-or-later
"""Run the firmware keypad against a tracked panel. Compare every pixel after each input."""
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory
root=Path(__file__).resolve().parents[2]/'main'
def extract(source,start,end):
    s=(root/source).read_text()
    i=s.index(start)
    return s[i:s.index(end,i)]
code=r'''
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <assert.h>
#include "font_menu.h"
#define VL 160
#define TN_MEETS_TASK 1
#define ESP_OK 0
#define DMC_PORT_PEN 'p'
#define DMC_PORT_COLOR 'd'
#define pdMS_TO_TICKS(n) (n)
#define s_disp 0
static uint8_t s_vlcd[VL*VL];
static uint16_t s_strip[6144], panel[480*480];
static uint16_t pal[]={0x0123,0x4567,0x89ab},grid[]={0xcdef,0xff00,0x7c00};
static bool fail,s_t18,s_power_req,s_low_exit;
static unsigned frames,pixels,partial,total,last;
static int esp_lv_adapter_dummy_draw_blit(int display,int x,int y,int right,int bottom,uint16_t *data,bool sync){
    assert(sync && x>=0 && right<=480 && y>=0 && bottom<=480);
    assert(!((x|y|right|bottom)&1) && x<right && y<bottom);
    int w=right-x,h=bottom-y;
    assert(w*h<=6144);
    if(fail){fail=false;return -1;}
    for(int k=0;k<h;k++)memcpy(panel+(y+k)*480+x,data+k*w,w*2);
    pixels+=w*h;
    return 0;
}
#include "t18_pad.h"
static void vlcd_present(void){
    frames++;
    pixels=0;
    if(on_pad_mask && on_pad_blit(pal,grid)){
        assert(pixels<=2*162*102+288*48);
        partial++;
        total+=pixels;
    }else{
        for(int y=0;y<480;y++)for(int x=0;x<480;x++){
            int i=s_vlcd[(y/3)*160+x/3];
            panel[y*480+x]=__builtin_bswap16((x%3==2||y%3==2?grid:pal)[i]);
        }
    }
    for(int y=0;y<480;y++)for(int x=0;x<480;x++){
        int i=s_vlcd[(y/3)*160+x/3];
        uint16_t value=(x%3==2||y%3==2?grid:pal)[i];
        assert(panel[y*480+x]==__builtin_bswap16(value));
    }
}
static void vlcd_clear(uint8_t c){memset(s_vlcd,c,sizeof s_vlcd);}
static const char *events;
static int64_t now;
static int64_t esp_timer_get_time(void){return now;}
static void vTaskDelay(unsigned n){assert(n==4);now+=1000*n;}
static int keys_poll(void){return *events=='A'?1:*events=='B'?2:*events=='C'?4:0;}
static bool touch_panel(int *x,int *y){
    char c=*events;
    assert(c);events++;
    if(c=='!'){fail=true;return false;}
    if(c=='J'||c=='H'){*x=180;*y=c=='J'?315:120;return true;}
    if(c=='X'||c=='Y'||(c>='0'&&c<='9')){
        int k=c=='X'?9:c=='Y'?11:c=='0'?10:c-'1';
        *x=80+(k%3)*160;*y=(28+16+(k/3)*33)*3;return true;
    }
    return false;
}
'''
code+=extract('main.c','static void vlcd_rect(int','/* Small 5-pixel')
code+=extract('main.c','static void vlcd_text_center(int','\n}')+'\n}\n'
code+='static inline int dc_net_hit'+(root/'dmc_online.h').read_text().split('static inline int dc_net_hit',1)[1]
code+=extract('dmc_online.inc','static void dc_net_big(','static void dc_net_card(')
code+=extract('dmc_online.inc','static const char *u4_title(','static bool dc_net_send(')
code+=r'''
static void check(char mode,const char *script,const char *expected){
    events=script; char pin[7]={0};
    bool ok=dc_net_choose(pin,mode);
    assert(ok==(expected!=NULL) && (!ok||!strcmp(pin,expected)));
    assert(!*events && !on_pad_mask && !fail);
}
int main(void){
    s_t18=true;
    check('Z',"JJJ.H","");
    check('Z',".J.1.2.3.4.5.6.Y","123456");
    printf("PIN: %u pixels for six taps vs %u full\n",total,6*480*480);
    check('Z',".J.000.0.1.2.X.2.3.4.Y","001234");
    check('K',".J.X.9.8.Y.7.6.5.4.X.0.Y","987650");
    check('Z',".J.3.4.C.H","");
    check('Z',".J.3.4.C.C",NULL);
    check('Z',".A.B.B.B.B.B.B.B.B","111111");
    check('Z',".J.!7.1.0.5.8.2.Y","710582");
    check('Z',".B","");
    for(int d=0;d<10;d++){
        char line[64],expected[7];
        for(int j=0;j<6;j++)expected[j]='0'+((d+3*j)%10);
        expected[6]=0;
        snprintf(line,sizeof line,".J.%c.%c.%c.%c.%c.%c.Y",expected[0],expected[1],
                 expected[2],expected[3],expected[4],expected[5]);
        check('Z',line,expected);
    }
    last=partial;s_t18=false;
    check('K',".J.1.2.3.4.5.6.Y","123456");
    assert(last<partial);
    for(const char *mode="DPWJCHTXYIVLGRFMUBSNAOQrgdsxaplm";*mode;mode++){
        check(*mode,".J.0.1.2.3.X.4.5.6.Y","012456");
        check(*mode,".H","");
        check(*mode,".J.1.2.C.C",NULL);
    }
    check('?',".0.2.3.4.5.6.Y","023456");
    check('?',".C",NULL);
    printf("PASS %u menu frames, %u partial refreshes\n",frames,partial);
}
'''
with TemporaryDirectory() as t:
    f=Path(t)/'menu.c'
    f.write_text(code)
    exe=Path(t)/'menu'
    run(['cc','-O2','-std=c17','-I',root,f,'-o',exe],check=True)
    run([exe],check=True)
