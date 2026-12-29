#pragma once
#include "digivice.h"
#include <stdlib.h>

// Coordinates are in the rotated, logical display space used by Pocket Pikachu.
typedef struct {
    int64_t since;
    int x, y;
    uint8_t arrow;
    bool down, blocked, from_edge, moved, held, fired;
} DvGesture;

static inline unsigned dv_touch_game(DvGesture *g,DvModel model,bool down,int x,int y,
                                     int side,int64_t now,int pad_zoom)
{
    if (!down) {
        unsigned tap = model==DV_ARK && g->down && !g->blocked && !g->fired &&
                       !g->held && !g->moved ? g->arrow : 0;
        *g=(DvGesture){0};
        return tap;
    }
    if (g->blocked || g->fired) return 0;
    uint8_t edge=cls_pm_point(x,y,side,false,&g->from_edge);
    uint8_t arrow=(edge&(CLS_PM_UP|CLS_PM_LEFT))?DV_PREV:
                  (edge&(CLS_PM_DOWN|CLS_PM_RIGHT))?DV_NEXT:0;
    // Layout is common to the three Digivices. The core translates
    // the logical keys to the different physical lines on each ROM.
    if(edge&CLS_PM_LEFT)arrow=DV_BACK;
    else if(edge&CLS_PM_RIGHT)arrow=DV_OK;
    // Allow a thumb to land slightly inside the rim. Keep a centre zone
    // for a purely vertical gesture and preserve the nearest-edge rule.
    if(!arrow && x>=0 && y>=0 && x<side && y<side) {
        int horizontal=2*x-side,vertical=2*y-side;
        if(abs(horizontal)>abs(vertical)) {
            if(abs(horizontal)>=side/5)arrow=horizontal<0?DV_BACK:DV_OK;
        } else if(abs(vertical)>=side/5)arrow=vertical<0?DV_PREV:DV_NEXT;
    }
    if(model!=DV_ARK) {
        // These two devices have no card reader. No need to defer a
        // tap for a possible slash. Lock the direction until release.
        if(!g->down) {
            g->down=true;g->held=true;g->arrow=arrow;
        }
        return g->arrow;
    }
    // On the green BATTLE screen the two actual side buttons are drawn
    // near the bottom. A tap directly on them would otherwise be Down.
    if(pad_zoom>0 && pad_zoom<=4) {
        int cx=x-side/2,cy=y-side/2;
        if(abs(cx)>=6*pad_zoom && abs(cx)<=32*pad_zoom &&
           cy>=27*pad_zoom && cy<=45*pad_zoom)
            arrow=cx<0?DV_BACK:DV_OK;
    }
    // Defer an edge tap so a slash starting at either rim never also moves
    // the selection. A stationary hold gives the ROM native key repeat.
    if (!g->down) {
        g->down=true;g->since=now;g->x=x;g->y=y;g->arrow=arrow;
        // No Card Slash while the four-way prompt is active. Give the
        // guest the horizontal edge now, once, even for a short tap.
        if(pad_zoom && (arrow==DV_BACK || arrow==DV_OK)) {
            g->held=true;
            return arrow;
        }
        return 0;
    }
    if (g->held) return g->arrow;
    int dx=abs(x-g->x),dy=abs(y-g->y);
    // Retain the original direction despite contact jitter. Once a stroke
    // has left the tap area, releasing it must never send another key.
    if (dx>side/6 || dy>side/6) g->moved=true;
    if (dy>=side/4 && dy*4>=dx*5 && now-g->since<=850000) {
        g->fired=true;
        return DV_SLASH;
    }
    if (!g->moved && g->arrow && now-g->since>=230000) {
        g->held=true;
        return g->arrow;
    }
    return 0;
}

static inline unsigned dv_touch(DvGesture *g,DvModel model,bool down,int x,int y,int side,int64_t now)
{
    return dv_touch_game(g,model,down,x,y,side,now,0);
}

// Hold C first and use A/B for a physical direction on any Digivice.
// Consume the whole chord, including an A or B released after C.
static inline unsigned dv_ark_chord(bool *used,unsigned raw) {
    if(!raw)*used=false;
    if((raw&4) && (raw&3))*used=true;
    if(!*used)return ((raw&1)?DV_BACK:0) | ((raw&2)?DV_OK:0);
    if(!(raw&4))return 0;
    return (raw&3)==1?DV_NEXT:(raw&3)==2?DV_PREV:0;
}
