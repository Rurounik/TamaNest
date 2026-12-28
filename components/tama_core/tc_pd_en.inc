// SPDX-License-Identifier: GPL-3.0-or-later
/* Pocket Designer, JP 2013. The emulator task follows the two blitters
 * and latches their arguments at LCD commit. Only the copy being sent
 * to the panel is labelled. Keep all guest pixels and saves untouched. */
typedef struct { uint32_t id; uint8_t x,y; } PdBlit;
enum { PD_CAP=192, PD_INK=0x190e, PD_WHITE=0xffff, PD_PLUM=0x48f0, PD_ROSE=0xa14f, PD_BLUE=0x11f0 };
#ifdef EXT_RAM_BSS_ATTR
static EXT_RAM_BSS_ATTR PdBlit pd_log[2][PD_CAP];
#else
static PdBlit pd_log[2][PD_CAP];
#endif
static unsigned pd_write, pd_count, pd_ready;

static void pd_clear(void)
{
    pd_write=pd_count=pd_ready=0;
}

static void pd_append(unsigned x,unsigned y,uint32_t id)
{
    if (pd_count<PD_CAP) pd_log[pd_write][pd_count++]=(PdBlit){id,x,y};
    else pd_count=PD_CAP+1; /* skip overflowed frames, never publish half a line */
}

static void pd_record(unsigned x,unsigned y,uint32_t addr)
{
    x&=0xffff; y&=0xffff;
    uint32_t id=addr-0x02000000u;
    if (id<0x800000u && x<TC_PS_W && y<TC_PS_H) pd_append(x,y,id);
}

/* A second text routine paints the shop and some help pages without
 * invoking the sprite blitter. Only inspect read-only, terminated menu
 * strings. It gives the centre of the first 12x14 glyph in r9 and r4. */
#define PD_TEXT 0x1000000u
static __attribute__((noinline)) void pd_line(const Emu *e,unsigned x,unsigned y,uint32_t address)
{
    x-=6; y-=7;
    uint32_t off=address-0x02000000u;
    if (x>TC_PS_W-12 || y>TC_PS_H-14 || off<0x485000u || off>=0x492000u ||
        (off&65535u)>65536u-18u || e->flash_busy || e->flash_autoselect) return;
    const uint8_t *block=e->rom_blk[off>>16];
    if (!block) return;
    const uint8_t *str=block+(off&65535u);
    unsigned len=0;
    while (len<17 && str[len]) ++len;
    if (!len || str[len] || x+13*len-1>TC_PS_W) return;
    for (unsigned i=0;i<len;i++) pd_append(x+i*13,y,PD_TEXT+str[i]);
}

static void pd_end_frame(bool full)
{
    /* The name editor sends cursor-only frames between full repaints. */
    if (full && pd_count==1 && (pd_log[pd_write][0].id==0x355218u ||
        pd_log[pd_write][0].id==0x35519cu)) { pd_count=0; return; }
    /* The profile editor alternates its values and blank glyphs without
     * drawing a new page. Carry over only the controls and date format. */
    if (full && pd_count && pd_count<=PD_CAP && pd_log[pd_write][0].x==54 &&
        pd_log[pd_write][0].y==23) {
        const PdBlit *old=pd_log[pd_write^1];
        bool edit=false;
        for (unsigned i=0;i<pd_ready;i++) if (old[i].id==0x2dc760) edit=true;
        if (edit) for (unsigned i=0;i<pd_ready;i++) {
            const uint32_t id=old[i].id;
            if (id==0x2dc760 || id==0x28ab6c || id==0x28a8d8)
                pd_append(old[i].x,old[i].y,id);
        }
    }
    pd_ready=full && pd_count<=PD_CAP ? pd_count : 0;
    pd_write^=1;
    pd_count=0;
}

/* Five columns per character, least significant pixel at the top. */
static const uint8_t pd_font[59][5]={
    ['!'-32]={0,0,95,0,0}, ['?'-32]={2,1,81,9,6}, ['.'-32]={0,0,96,0,0},
    [','-32]={0,64,32,0,0}, ['+'-32]={8,8,62,8,8}, ['-'-32]={8,8,8,8,8},
    ['/'-32]={32,16,8,4,2}, [39-32]={0,0,3,0,0}, [':'-32]={0,0,54,0,0},
    ['0'-32]={62,81,73,69,62},{0,66,127,64,0},{98,81,73,73,70},{34,65,73,73,54},
    {24,20,18,127,16},{39,69,69,69,57},{62,73,73,73,50},{1,1,113,9,7},
    {54,73,73,73,54},{38,73,73,73,62},
    ['A'-32]={126,9,9,9,126},{127,73,73,73,54},{62,65,65,65,34},{127,65,65,34,28},
    {127,73,73,73,65},{127,9,9,9,1},{62,65,73,73,122},{127,8,8,8,127},
    {0,65,127,65,0},{32,64,65,63,1},{127,8,20,34,65},{127,64,64,64,64},
    {127,2,12,2,127},{127,4,8,16,127},{62,65,65,65,62},{127,9,9,9,6},
    {62,65,81,33,94},{127,9,25,41,70},{38,73,73,73,50},{1,1,127,1,1},
    {63,64,64,64,63},{31,32,64,32,31},{127,32,24,32,127},{99,20,8,20,99},
    {3,4,120,4,3},{97,81,73,69,67}
};

typedef uint16_t (*PdCanvas)[TC_PS_W];
static void pd_fill(PdCanvas out,int x,int y,int w,int h,uint16_t ink)
{
    for (int j=y;j<y+h;j++) if ((unsigned)j<TC_PS_H)
        for (int i=x;i<x+w;i++) if ((unsigned)i<TC_PS_W) out[j][i]=ink;
}

static void pd_label(PdCanvas out,int x,int y,int w,int h,const char *s,uint16_t ink,uint16_t paper)
{
    int n=0; while (s[n]) ++n;
    if (w<6*n-1 || h<7 || n==0 || x<0 || y<0 || x+w>TC_PS_W || y+h>TC_PS_H) return;
    /* Integer pixel edges, with both outside stems thickened equally
     * when a four-letter label has only 40 pixels at native LCD size. */
    static const uint8_t xs[][6]={
        {0,1,2,3,4,5}, {0,2,3,4,5,7}, {0,2,4,5,7,9}, {0,2,4,6,8,10}
    };
    static const uint8_t ys[][8]={
        {0,1,2,3,4,5,6,7}, {0,2,3,4,6,7,8,10},
        {0,2,4,5,7,8,10,12}, {0,2,4,6,8,10,12,14}
    };
    int scale=(w>=n*11 && h>=16) ? 3 : (w>=n*10 && h>=14) ? 2 :
              (w>=n*8 && h>=12) ? 1 : 0;
    if (h==14 && (w==188 || w==138)) scale=w>=n*8 ? 1 : 0;
    const uint8_t *cx=xs[scale], *cy=ys[scale];
    int step=cx[5]+1;
    if (w>=(step+1)*n && h>=12) ++step;
    pd_fill(out,x,y,w,h,paper);
    int left=x+(w-(n-1)*step-cx[5])/2, top=y+(h-cy[7])/2;
    for (int i=0;i<n;i++,left+=step) {
        unsigned id=(unsigned char)s[i]-32u;
        if (id>=59) continue;
        for (int a=0;a<5;a++) for (int b=0;b<7;b++) if ((pd_font[id][a]>>b)&1)
            pd_fill(out,left+cx[a],top+cy[b],cx[a+1]-cx[a],cy[b+1]-cy[b],ink);
    }
}

/* The two font banks use fixed strides. Codes 0x6d..0x76 are digits.
 * Match complete printed lines, never write back to a string or font. */
static unsigned pd_char(uint32_t id)
{
#define BANK(start,stride,code,num) if (id-(start)<(stride)*(num) && (id-(start))%(stride)==0) return (code)+(id-(start))/(stride)
    if (id>=PD_TEXT) return id-PD_TEXT;
    BANK(0x6285cu,96,1,80);
    BANK(0x6ad64u,96,0x51,28);
    BANK(0x68734u,68,0x6d,10);
    BANK(0x68f64u,96,0x77,80);
    BANK(0x6b840u,96,0xe0,29);
    BANK(0x6465cu,200,0x101,80);
    BANK(0x701a0u,200,0x151,28);
    BANK(0x76e90u,200,0x16d,10);
    BANK(0x6c320u,200,0x177,80);
    BANK(0x71780u,200,0x1e0,29);
#undef BANK
    return 0;
}

#include "tc_pd_words.inc"

/* Bounds are relative to the graphic, not the touch pad. The vertical
 * launcher buttons have a separate illustration below the text. */
static void pd_graphic(PdCanvas out,int x,int y,uint32_t id)
{
    const char *s;
    int w;
    uint16_t ink=PD_ROSE;
#define BOX(dx,dy,bw,bh,txt,fg,bg) pd_label(out,x+(dx),y+(dy),bw,bh,txt,fg,bg)
#define LIGHT(dx,dy,bw,bh,txt) BOX(dx,dy,bw,bh,txt,PD_INK,PD_WHITE)
#define DARK(dx,dy,bw,bh,txt) BOX(dx,dy,bw,bh,txt,PD_WHITE,PD_PLUM)
    switch (id) {
    case 0x3734a8: BOX(8,72,84,24,"DESIGN",PD_WHITE,PD_ROSE); return;
    case 0x37552c: DARK(15,37,68,14,"LINK"); return;
    case 0x374b1c: s="SHOP"; break;
    case 0x375024: s="NET"; break;
    case 0x37603c: s="TOOLS"; break;
    case 0x376544: s="SETUP"; break;

    case 0x376a4c: s="SOUND"; goto tile;
    case 0x377594: s="LIGHT"; goto tile;
    case 0x3780dc: s="CLOCK"; goto tile;
    case 0x378c24: s="THEME"; goto tile;
    case 0x37976c: s="MEALS"; goto tile;
    case 0x37a2b4: s="SNACKS"; goto tile;
    case 0x37adfc: s="CLOTHES"; goto tile;
    case 0x37b940: s="ACCESS."; goto tile;
    case 0x37c488: s="TOYS"; goto tile;
    case 0x37cfd0: s="ROOM"; goto tile;
    case 0x37db18: s="CARDS"; goto tile;
    case 0x37e660: s="PLANNER"; goto tile;
    case 0x37f1a8: s="MEMO"; goto tile;
    case 0x37fcf0: s="ALARM"; goto tile;
    case 0x380838: s="TAMADEX"; goto tile;
    case 0x381380: s="FORTUNE"; goto tile;
    case 0x381ec8: s="PROFILE"; goto tile;
    case 0x382a10: s="PARTS"; goto tile;

    case 0x28a8d8: s="OK"; goto button;
    case 0x28ab6c: s="BACK"; ink=PD_BLUE; goto button;
    case 0x28ae00: s="YES"; goto button;
    case 0x28b094: s="NO"; ink=PD_BLUE; goto button;
    case 0x28bdd0: s="HELP"; ink=PD_PLUM; goto button;
    case 0x2b82b4: s="ERASE"; goto button;
    case 0x2c18a4: s="SKIP"; ink=PD_BLUE; goto button;
    case 0x2c1b38: s="EDIT"; goto button;
    case 0x348020: s="LINK"; goto button;
    case 0x3482b4: s="STOP"; ink=PD_BLUE; goto button;

    case 0x271344: s="MEALS"; goto category;
    case 0x272954: s="SNACKS"; goto category;
    case 0x273f64: s="CLOTHES"; goto category;
    case 0x275574: s="ACCESSORIES"; goto category;
    case 0x276b84: s="TOYS"; goto category;
    case 0x278194: s="ROOM"; goto category;
    case 0x2797a4: s="CARDS"; goto category;
    case 0x27adb4: DARK(4,5,90,39,"MESSAGE"); return;
    case 0x27b794: DARK(4,5,90,39,"AVATAR"); return;
    case 0x3556c0: DARK(0,0,106,26,"BRIGHTNESS"); return;
    case 0x35633c: DARK(0,0,80,22,"SOUND"); return;
    case 0x281154: BOX(20,124,180,30,"PLEASE WAIT",PD_WHITE,0); return;
    case 0x1a9954: LIGHT(15,55,190,35,"SAVING..."); return;
    case 0x285d18: LIGHT(16,18,188,44,"LOW BATTERY"); return;

    case 0x34737c: LIGHT(0,0,136,22,"TAMAGOTCHI P'S"); return;
    case 0x347960: LIGHT(0,0,156,22,"P'S STATION"); return;
    case 0x348548: DARK(0,0,168,25,"WAITING..."); return;
    case 0x3499b4: DARK(0,0,168,25,"LINKING..."); return;
    case 0x34ae20: case 0x34d814:
        DARK(0,0,170,25,"LINKING...");
        LIGHT(0,55,170,22,"ON P'S SELECT");
        LIGHT(0,77,170,22,"P'S / ITEM TRADE");
        LIGHT(0,99,170,id==0x34ae20?27:31,id==0x34ae20?"SEND AN ITEM":"RECEIVE AN ITEM");
        return;
    case 0x35035c: DARK(0,0,168,26,"LINK FAILED"); return;
    case 0x3517c8: DARK(0,0,186,26,"LINK FAILED");
        LIGHT(0,66,186,25,"PICK AN ITEM");
        LIGHT(0,91,186,25,"EXCEPT STAMPS"); return;
    case 0x2c217c: DARK(0,0,128,72,"NEED MORE POINTS"); return;

    case 0x1e2608:
        BOX(120,142,38,17,"PLAY",PD_WHITE,PD_ROSE);
        BOX(175,142,38,17,"BACK",PD_WHITE,PD_BLUE);
        return;
    case 0x3303f8: DARK(0,0,130,60,"SOLD!"); return;
    case 0x33134c: DARK(0,0,130,32,"TRY AGAIN"); return;
    case 0x331b7c: DARK(0,0,100,54,"TRY AGAIN"); return;
    case 0x3334c8: BOX(2,6,38,17,"BACK",PD_WHITE,PD_ROSE); return;
    case 0x333780: BOX(2,6,38,17,"PLAY",PD_WHITE,PD_ROSE); return;
    case 0x333a38: DARK(0,0,150,34,"TAMA TOUCH"); return;
    case 0x33443c: DARK(0,0,148,18,"DREAM DANCE"); return;
    case 0x1f095c: LIGHT(161,8,43,22,"POINTS"); return;
    case 0x344830: DARK(39,4,109,20,"WELCOME!"); return;
    case 0x2c55f4: case 0x2c5b50: s="A/KA"; goto tab;
    case 0x2c60ac: case 0x2c6608: s="SA/TA"; goto tab;
    case 0x2c6b64: case 0x2c70c0: s="NA/HA"; goto tab;
    case 0x2c761c: case 0x2c7b78: s="MA/YA"; goto tab;
    case 0x2c80d4: case 0x2c8630: s="RA/WA"; goto tab;
    case 0x2d85dc: DARK(0,0,120,32,"TAMADEX"); return;
    case 0x2d93e0: LIGHT(3,3,80,42,"TRAINEE"); return;
    case 0x2d9c18: LIGHT(3,3,80,42,"ROOKIE"); return;
    case 0x2da450: LIGHT(3,3,80,42,"PRO"); return;
    case 0x2dac88: DARK(3,3,80,42,"STAR DESIGNER"); return;
    case 0x2db4c0: case 0x2dc760: {
        if (x+114>TC_PS_W || y+83>TC_PS_H) return;
        uint16_t paper=out[y+20][x];
        BOX(37,22,12,18,"/",PD_INK,paper);
        BOX(70,22,12,18," ",PD_INK,paper);
        BOX(101,0,13,18,"Y",PD_INK,paper);
        if (id==0x2db4c0) {
            BOX(8,0,49,18,"GENDER",PD_INK,paper);
            BOX(16,44,47,16,"SIGN",PD_INK,paper);
            BOX(16,66,47,16,"HOBBY",PD_INK,paper);
        }
        return;
    }
    case 0x2dda00: {
        if (x+114>TC_PS_W || y+83>TC_PS_H) return;
        uint16_t paper=out[y+20][x];
        BOX(16,0,98,17,"DREAM JOB",PD_INK,paper);
        BOX(16,22,98,17,"FAVORITE FOOD",PD_INK,paper);
        BOX(16,44,98,17,"FAVORITE CLASS",PD_INK,paper);
        BOX(16,66,98,17,"CRUSH",PD_INK,paper);
        return;
    }
    case 0x2dff40: DARK(0,0,158,22,"PICK A READING"); return;
    case 0x2e0614: LIGHT(21,8,94,34,"LUCK"); return;
    case 0x2e1384: LIGHT(21,8,94,34,"MATCH"); return;
    case 0x2e20f4: LIGHT(21,8,94,34,"LOVE"); return;
    case 0x2e2e64: LIGHT(21,8,94,34,"FRIENDS"); return;
    case 0x2e3bd4: DARK(0,0,180,24,"PICK A MATCH"); return;
    case 0x2e4450: DARK(0,0,116,32,"YOUR COLOR?"); return;
    case 0x2e4b9c: DARK(0,0,104,32,"THEIR COLOR?"); return;
    case 0x2b8548: DARK(0,0,96,24,"READY"); return;
    case 0x2b919c: DARK(0,0,144,34,"START!"); return;
    case 0x2bac78: DARK(24,0,62,150,"GREAT"); return;
    case 0x2bccd8: DARK(0,0,96,30,"TRY AGAIN"); return;
    case 0x2bd28c: DARK(0,0,96,30,"KEEP GOING"); return;
    case 0x2bd838: DARK(0,0,96,30,"ALMOST!"); return;
    case 0x2bdde4: DARK(0,0,96,30,"NICE!"); return;
    case 0x3875c8: s="AUCTION"; goto net;
    case 0x3880e4: s="NET SHOP"; goto net;
    case 0x388c04: s="ARCADE"; goto net;
    case 0x389724: s="AUCTION"; goto closed;
    case 0x38a240: s="NET SHOP"; goto closed;
    case 0x38ad58: s="ARCADE"; goto closed;
    case 0x38ceb8: s="DREAM ROOM"; goto closed;
    case 0x38b878: DARK(1,2,74,35,"AUCTION"); return;
    case 0x38c398: LIGHT(1,2,56,24,"DREAM"); LIGHT(1,26,56,24,"ROOM"); return;
    case 0x38d9d4: DARK(5,14,78,22,"TOPPINGS"); return;
    case 0x38e294: DARK(20,5,48,40,"PATTERN"); return;
    case 0x38eb4c: DARK(4,14,80,22,"DECOR"); return;
    case 0x38f40c: LIGHT(1,5,42,22,"ITEMS"); return;
    case 0x38f6d8: LIGHT(3,2,38,27,"STATS"); return;
    case 0x38f9a4: LIGHT(1,6,42,20,"EXIT"); return;
    default: return;
    }
    LIGHT(5,32,40,12,s);
    return;
tab:
    if (x+54<=TC_PS_W && y+46<=TC_PS_H) BOX(3,12,48,30,s,PD_INK,out[y+8][x+27]);
    return;
tile:
    /* Preserve the product illustration and the frame of the tile. */
    w=id==0x382a10 ? 100 : (id==0x37db18 ? 71 : 76);
    if (x+50>TC_PS_W || y+114>TC_PS_H) return;
    pd_fill(out,x+6,y+4,36,w,out[y+36][x+7]);
    /* A small lozenge above the label follows the original tile colour. */
    pd_fill(out,x+22,y+15,5,5,PD_WHITE);
    pd_fill(out,x+19,y+17,11,1,PD_WHITE);
    pd_fill(out,x+24,y+12,1,11,PD_WHITE);
    pd_fill(out,x+3,y+29,43,22,PD_WHITE);
    BOX(3,30,43,20,s,PD_WHITE,PD_PLUM);
    return;
category:
    DARK(1,id==0x2797a4?75:84,100,id==0x2797a4?35:26,s);
    return;
button:
    BOX(3,3,40,22,s,PD_WHITE,ink);
    return;
closed:
    if (id==0x38ceb8) {
        DARK(2,2,57,18,"CLOSED"); LIGHT(2,20,57,14,"22-07");
    } else {
        DARK(45,2,57,18,"CLOSED"); LIGHT(45,20,57,14,"22-07");
    }
    DARK(2,34,100,18,s);
    return;
net:
    DARK(2,35,100,17,s);
#undef DARK
#undef LIGHT
#undef BOX
}

static const char *pd_lookup(uint32_t key)
{
    unsigned lo=0,hi=sizeof pd_words/sizeof pd_words[0];
    while (lo<hi) {
        unsigned i=lo+(hi-lo)/2;
        if (pd_words[i].key==key) return pd_words[i].en;
        if (pd_words[i].key<key) lo=i+1;
        else hi=i;
    }
    return NULL;
}

void tc_pd_overlay(uint16_t out[TC_PS_H][TC_PS_W])
{
    const PdBlit *a=pd_log[pd_write^1];
    bool typing=false, profile=false, guide=false, product=false;
    for (unsigned i=0;i<pd_ready;i++) {
        uint32_t id=a[i].id;
        if (id==0x35513cu || id==0x355294u || id==0x35519cu || id==0x355218u) typing=true;
        if (id>=0x2d93e0u && id<=0x2deca0u) profile=true;
        if (id==0x2957c4u) guide=true;
        if (id==0x2ae7b8u) product=true;
    }
    for (unsigned i=0;i<pd_ready;) {
        int x=a[i].x,y=a[i].y;
        unsigned ch=pd_char(a[i].id);
        if (!ch) {
            pd_graphic(out,x,y,a[i].id);
            i++;
            continue;
        }
        const bool large=ch>=256;
        const int h=large?21:14;
        unsigned start=i;
        uint32_t hash=2166136261u;
        do {
            hash=(hash^(ch&255u))*16777619u;
            ++i;
            if (i==pd_ready || a[i].y!=y || a[i].x<=a[i-1].x ||
                a[i].x-a[i-1].x>(large?21:15)) break;
            ch=pd_char(a[i].id);
        } while (ch && (ch>=256)==large);
        /* Don't treat the name input, keyboard, profile or typed memo
         * as a menu when its contents happen to spell a label. */
        if (typing && y>=32 && !(large && y==105)) continue;
        if (profile && !(x==54 && y==23) && !(x==73 && y==67)) continue;
        if (i-start==1 && (x!=136 || y!=30)) continue;
        const char *en=pd_lookup(hash);
        if (!en) continue;
        int w=a[i-1].x-x+(large?18:12);
        int need=0;
        for (const char *t=en;*t;t++) need+=6;
        if (x+w>TC_PS_W || y+h>TC_PS_H) continue;
        /* The two-line buttons have a common left edge. Short labels
         * can use the blank area on their right, up to the next field. */
        int edge=TC_PS_W-4;
        if (x==136 && (y==30 || y==86)) edge=170;
        if (x==113 || x==110) edge=204;
        for (unsigned j=0;j<pd_ready;j++)
            if (a[j].x>=x+w && a[j].x<edge && a[j].y>=y && a[j].y<y+h)
                edge=a[j].x;
        if (need>w && x+need<=edge) w=need;
        if (x==152 && edge>=208 && y<70) w=56;
        if (large && x==21 && edge>=152 && (y==19 || y==20 || y==78)) w=133;
        if (x==113 && edge>=202 && y<104) w=89;
        if (product && y==45 && x>=104 && x<=111 && edge>=200) w=200-x;
        if (guide && x>=16 && y<130 && x+w<=207) {
            /* Dialogue boxes have the same inset throughout each column. */
            int left=(y<55 && x>=68)?68:18;
            if (x>=left && edge>=202) { x=left; w=188-(left-18); }
        }
        if (x==136 && (y==30 || y==86)) w=32;
        if (profile && x==73 && y==67 && w<86) w=86;
        uint16_t bg=out[y][x];
        if (x==113 && w==89) bg=out[y][112];
        if (guide && x==18) bg=out[y][17];
        /* Backdrops can be dark. Pick contrasting ink for both themes. */
        unsigned luma=6u*(bg>>11)+6u*((bg>>5)&63u)+2u*(bg&31u);
        pd_label(out,x,y,w,h,en,luma<300?PD_WHITE:PD_INK,bg);
    }
}
