// SPDX-License-Identifier: GPL-3.0-or-later
// Host test from the project root, with one or more personal cartridges:
// cc -std=gnu17 -Imain -Icomponents/dmc -c tests/digivice.c -o /tmp/dvtest.o
// c++ -std=c++20 -O2 -Icomponents/dmc/compat -Icomponents/dmc /tmp/dvtest.o components/dmc/digivice.cpp components/dmc/isa/unsp_amalgam.cpp -o /tmp/dvtest
// /tmp/dvtest path/to/*.bin
#include <assert.h>
#include <string.h>
#include <unistd.h>
#include "classic_game.h"
#include "digivice_input.h"

static unsigned swipe(int side,int sign)
{
    DvGesture g={0};
    unsigned seen=0;
    for(int i=0;i<=16;i++) {
        int y=(side-1)*(sign>0?i:16-i)/16;
        unsigned k=dv_touch(&g,DV_ARK,true,side/2,y,side,20000*i);
        if(k) {assert(k==DV_SLASH && !seen);seen=k;}
    }
    assert(!dv_touch(&g,DV_ARK,true,side/2,side/2,side,400000));
    assert(!dv_touch(&g,DV_ARK,false,0,0,side,410000));
    assert(seen==DV_SLASH);
    return seen;
}

static void pad(int side)
{
    bool chord=false;
    assert(!dv_ark_chord(&chord,4) && !chord);
    assert(dv_ark_chord(&chord,5)==DV_NEXT && chord);
    assert(!dv_ark_chord(&chord,1) && chord);
    assert(!dv_ark_chord(&chord,0) && !chord);
    assert(dv_ark_chord(&chord,6)==DV_PREV && chord);
    assert(!dv_ark_chord(&chord,4) && chord);
    assert(!dv_ark_chord(&chord,0) && !chord);
    assert(dv_ark_chord(&chord,1)==DV_BACK && dv_ark_chord(&chord,2)==DV_OK);
    assert(dv_pins(DV_ARK,swipe(side,1))==0x800);
    assert(dv_pins(DV_ARK,swipe(side,-1))==0x800);
    DvGesture g={0};
    int mid=side/2;
    assert(!dv_touch(&g,DV_ARK,true,mid,side/10,side,0));
    assert(!dv_touch(&g,DV_ARK,true,mid+side/8,side/6,side,40000));
    assert(dv_touch(&g,DV_ARK,false,0,0,side,70000)==DV_PREV);
    assert(!dv_touch(&g,DV_ARK,true,mid,side*7/10,side,0));
    assert(dv_touch(&g,DV_ARK,false,0,0,side,70000)==DV_NEXT);
    for(int m=DV_D3;m<=DV_25;m++) {
        for(int i=0;i<4;i++) {
            int x=i<2?mid:i==2?1:side-2;
            int y=i>1?mid:!i?1:side-2;
            unsigned k=dv_touch(&g,m,true,x,y,side,100);
            if(m!=DV_ARK) {
                assert(k && dv_touch(&g,m,true,side-1-x,side-1-y,side,45000)==k);
                if(i>=2)assert(k==dv_ark_chord(&chord,i==2?1:2));
                assert(!(k&DV_SLASH));
            }
            unsigned up=dv_touch(&g,m,false,x,y,side,80000);
            const unsigned expected=i>=2 ? (i==2?DV_BACK:DV_OK)
                                                      : (i%2?DV_NEXT:DV_PREV);
            assert((k|up)==expected);
            assert((k==0)!=(up==0));
        }
        assert(!dv_touch(&g,m,true,mid,mid,side,0));
        assert(!dv_touch(&g,m,false,0,0,side,12000));
    }
    for(int i=0;i<2;i++) {
        int x=i?side*7/10:side*3/10;
        assert(!dv_touch(&g,DV_ARK,true,x,mid,side,0));
        assert(dv_touch(&g,DV_ARK,true,x,mid,side,240000)==(i?DV_OK:DV_BACK));
        assert(!dv_touch(&g,DV_ARK,false,x,mid,side,280000));
        int z=side==480?3:1;
        unsigned key=dv_ark_chord(&chord,i?2:1);
        assert(dv_pins(DV_ARK,key)==(i?0x20:0x10));
        // The press is immediate during a battle, even on the actual
        // button artwork. Drifting and release cannot add a second key.
        for(int icon=0;icon<2;icon++) {
            int tx=icon?mid+(i?19:-19)*z:x,ty=icon?mid+36*z:mid;
            assert(dv_touch_game(&g,DV_ARK,true,tx,ty,side,0,z)==key);
            assert(dv_touch_game(&g,DV_ARK,true,mid,1,side,45000,z)==key);
            assert(!dv_touch_game(&g,DV_ARK,false,0,0,side,50000,0));
        }
        // In the card reader a stroke may still start on either rim.
        assert(!dv_touch_game(&g,DV_ARK,true,x,mid,side,0,0));
        assert(dv_touch_game(&g,DV_ARK,true,x,1,side,85000,0)==DV_SLASH);
        assert(!dv_touch_game(&g,DV_ARK,false,0,0,side,90000,0));
    }
    assert(!dv_touch(&g,DV_ARK,true,1,mid,side,0));
    assert(!dv_touch(&g,DV_ARK,true,side-1,mid,side,80000));
    assert(!dv_touch(&g,DV_ARK,false,0,0,side,100000));
    assert(!dv_touch(&g,DV_ARK,true,mid,1,side,0));
    assert(dv_touch(&g,DV_ARK,true,mid,1,side,250000)==DV_PREV);
    assert(!dv_touch(&g,DV_ARK,false,mid,1,side,260000));
    assert(!dv_touch(&g,DV_ARK,true,mid,mid,side,0));
    assert(!dv_touch(&g,DV_ARK,true,mid,mid+side/5,side,40000));
    assert(!dv_touch(&g,DV_ARK,false,0,0,side,50000));
    assert(!dv_touch(&g,DV_ARK,true,mid,1,side,0));
    assert(!dv_touch(&g,DV_ARK,true,mid,side-1,side,900000));
    assert(!dv_touch(&g,DV_ARK,false,0,0,side,950000));
}
static int audible;
static void sample(int16_t v) { if(v) audible++; }

// D-Ark Red with the first card available. Run the same scene from a
// checkpoint three times: no gesture, then one stroke each way.
static void check_slash(Digivice *d,const char *save)
{
    uint32_t signature[3]={0};
    for(int trial=0;trial<3;trial++) {
        assert(dv_load(d,save));
        int frames=165;
        bool edge=true;
        for(int i=0;i<22000 && frames<460;i++) {
            unsigned k=0;
            if(edge && frames==170) k=DV_NEXT;
            if(edge && (frames==200 || frames==230)) k=DV_OK;
            if(edge && frames==290 && trial) k=swipe(480,trial==1?1:-1);
            int r=dv_run(d,1000,k,4096);
            assert(r!=DV_OFF && r!=DV_ERROR);
            dv_audio(d,32,NULL);
            edge=r==DV_FRAME;
            if(edge) frames++;
        }
        assert(frames==460);
        for(unsigned j=0;j<DV_SIDE*DV_SIDE;j++)
            signature[trial]=(signature[trial]^dv_display(d)[j])*16777619u;
    }
    assert(signature[1]==signature[2] && signature[1]!=signature[0]);
    assert(dv_load(d,save));
    puts("D-Ark Red card prompt advanced on both swipes, matching final images");
}

static void cartridge(const char *path)
{
    FILE *f=fopen(path,"rb");
    assert(f);
    uint32_t fp=2166136261u;
    for(int i=0;i<65536;i++) {
        int byte=fgetc(f);
        assert(byte>=0);
        fp=(fp^(unsigned)byte)*16777619u;
    }
    DvModel m=dv_model(fp);
    assert(m!=DV_UNKNOWN);
    uint32_t edition=dv_edition(f,m);
    fclose(f);
    const char *why=NULL;
    Digivice *d=dv_open(path,fp,&why);
    assert(d && !why);
    char save[]="/tmp/dv-XXXXXX";
    int fd=mkstemp(save);
    assert(fd>=0);close(fd);
    int frames=0,wakes=0;
    bool rising=true;
    audible=0;
    for(int i=0;i<30000 && frames<300;i++) {
        unsigned key=0;
        if(rising) {
            if(frames==100 || frames==110 || frames==120) key=DV_OK;
            if(m==DV_ARK && (frames==170 || frames==180)) key=swipe(480,frames==170?1:-1);
            if(frames==200 || frames==250) key=DV_POWER;
        }
        rising=false;
        int result=dv_run(d,1000,key,4096);
        assert(result!=DV_ERROR);
        dv_audio(d,32,sample);
        if(result==DV_OFF) {
            assert(++wakes<=2);
            int16_t a[DV_FIFO][3]={{0}};
            for(int j=0;j<DV_FIFO;j++) a[j][2]=8192;
            assert(dv_motion(d,a)==DV_OFF);
            assert(dv_save(d,save) && dv_load(d,save));
        }
        if(result!=DV_FRAME) continue;
        rising=true;
        if(++frames==165) {
            uint16_t copy[DV_SIDE*DV_SIDE];
            memcpy(copy,dv_display(d),sizeof copy);
            bool lit=false;
            for(unsigned k=0;k<DV_SIDE*DV_SIDE;k++) lit|=copy[k]!=0;
            assert(lit && dv_save(d,save) && dv_load(d,save));
            assert(!memcmp(copy,dv_display(d),sizeof copy));
            if(m==DV_ARK && edition==0x25139b43) check_slash(d,save);
        }
    }
    assert(frames==300 && audible>0 && wakes==(m==DV_25?0:2));
    assert(!truncate(save,12) && !dv_load(d,save));
    remove(save);
    dv_close(d);
    printf("%s  %d frames, %d native wakes, audio OK\n",dv_title(m,edition),frames,wakes);
}
int main(int argc,char **argv)
{
    pad(240);pad(480);
    assert(dv_pins(DV_D3,DV_OK|DV_BACK|DV_POWER)==0x1c0);
    assert(dv_pins(DV_ARK,DV_OK|DV_BACK|DV_POWER)==0x70);
    assert(dv_pins(DV_25,DV_OK|DV_BACK|DV_POWER)==0x140);
    assert(!dv_pins(DV_D3,DV_SLASH) && !dv_pins(DV_25,DV_SLASH));
    puts("Direction, tap, hold and vertical swipe checks passed");
    for(int i=1;i<argc;i++) cartridge(argv[i]);
    return 0;
}
