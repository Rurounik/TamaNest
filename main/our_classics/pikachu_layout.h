#pragma once
/* Pocket Pikachu: native 36x30 matrix, original indicator strip, no drawn controls.
 * All geometry is in physical LCD pixels. The adapter duplicates each to 2x2. */
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
enum { PP_KEY_A=1,PP_KEY_B=2,PP_KEY_START=4,PP_KEY_SELECT=8,PP_KEY_DOWN=16,PP_KEY_RIGHT=32,PP_KEY_UP=64,PP_KEY_LEFT=128 };
#define PP_LCD_TOP 40
#define PP_SELECT_US 500000LL
#define PP_MENU_US 1500000LL
#define PP_START_CYCLES 480000u /* 120ms of guest time */
#define PP_START_GAP 160000u
static inline uint8_t pp_touch_mask(int x,int y){
    if(x<0||x>=240||y<0||y>=240)return 0;
    int d=x;uint8_t key=PP_KEY_LEFT;
    if(239-x<d){d=239-x;key=PP_KEY_RIGHT;}
    if(y<d){d=y;key=PP_KEY_UP;}
    if(239-y<d){d=239-y;key=PP_KEY_DOWN;}
    return d<80?key:0;
}
typedef struct { int64_t c_since,menu_since;bool c_down,c_long,c_block,menu_down,menu_sent; } pp_controls;
typedef struct {uint8_t keys;bool start,menu;} pp_controls_event;
static inline pp_controls_event pp_controls_tick(pp_controls *s,uint8_t k,int64_t now){
    pp_controls_event e={.keys=(uint8_t)(k&3u)};
    if((k&3u)==3u){
        e.keys=0;s->c_down=false;s->c_long=false;s->c_block=true;
        if(!s->menu_down){s->menu_down=true;s->menu_since=now;}
        else if(!s->menu_sent&&now-s->menu_since>=PP_MENU_US){s->menu_sent=true;e.menu=true;}
        return e;
    }
    if(s->menu_down){ /* Release both before a chord can leak into the guest. */
        e.keys=0;
        if(k&3u)return e;
        s->menu_down=false;s->menu_sent=false;
    }
    if(s->c_block){if(!(k&4u))s->c_block=false;return e;}
    if(k&4u){
        if(!s->c_down){s->c_down=true;s->c_since=now;s->c_long=false;}
        if(now-s->c_since>=PP_SELECT_US)s->c_long=true;
        if(s->c_long)e.keys|=PP_KEY_SELECT;
    }else if(s->c_down){
        e.start=!s->c_long;s->c_down=false;s->c_long=false;
    }
    return e;
}
/* Fractional nearest-neighbour scaling, both axes exactly 20/3.
 * Boundaries alternate 6/7/7 physical pixels; no interpolation. */
static inline int pp_edge(int n){return n*20/3;}
static inline int pp_cell(int p){return ((p+1)*3-1)/20;}
static inline int pp_row(int y){return pp_cell(y-PP_LCD_TOP);}
static inline bool pp_digit_dot(uint8_t d,int x,int y){bool h=x>=3&&x<17;bool l=x>=1&&x<4,r=x>=16&&x<19;return ((d&1)&&h&&y>=1&&y<4)||((d&2)&&r&&y>=3&&y<15)||((d&4)&&r&&y>=16&&y<28)||((d&8)&&h&&y>=27&&y<30)||((d&16)&&l&&y>=16&&y<28)||((d&32)&&l&&y>=3&&y<15)||((d&64)&&h&&y>=14&&y<17);}
/* Distinct, simplified LCD indicators, same segment bits as the old adapter.
 * The actual SVG positions are 174_7 (left),171_7 (middle),168_7 (right). */
static inline bool pp_header_dot(const uint8_t *d,int x,int y){
    if(y<5||y>=35)return false;
    if(x>=85&&x<235){int i=(x-85)/30;return pp_digit_dot(d[i],(x-85)%30,y-5);}
    if(x>=75)return false;
    int i=x/25,u=x%25-12,v=y-20;
    if(i==0)return d[6]&&((u>=-1&&u<=1&&v>=-11&&v<=11)||(v>=-1&&v<=1&&u>=-10&&u<=10));
    if(i==1)return d[7]&&u>=-9&&u<=9&&v>=-9&&v<=10&&(u<=-7||u>=7||v>=8||v==-5||((u==-4||u==4)&&v<=-5)||v-u==9);
    return d[5]&&(((u*u+(v-1)*(v-1)<=64)&&(u*u+(v-1)*(v-1)>=36))||(v>=-12&&v<=-7&&u>=-1&&u<=1));
}
static inline void pp_render_line(const uint8_t *pix,const uint8_t *d,uint16_t *out,int x0,int x1,int y,const uint16_t pal[4]){
    if(y<PP_LCD_TOP){for(int x=x0;x<x1;x++){uint16_t c=pal[pp_header_dot(d,x,y)?3:0];*out++=c;*out++=c;}return;}
    const uint8_t *row=pix+pp_row(y)*36;
    int cell=pp_cell(x0),x=x0;
    while(x<x1){int end=pp_edge(cell+1);if(end>x1)end=x1;uint16_t c=pal[row[cell]&3u];while(x<end){*out++=c;*out++=c;++x;}++cell;}
}
/* A snapshot need only be decoded when the native LCD data/control changes. */
typedef struct {uint8_t raw[176],enabled;bool valid;} pp_lcd_cache;
static inline bool pp_lcd_changed(pp_lcd_cache *c,const uint8_t raw[176],uint8_t ctrl){
    uint8_t on=ctrl&8u;if(c->valid&&c->enabled==on&&(!on||!memcmp(c->raw,raw,176)))return false;
    memcpy(c->raw,raw,176);c->enabled=on;c->valid=true;return true;
}
