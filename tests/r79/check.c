/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <assert.h>
#include "classic_game.c"
static uint8_t cart[SPL_ROM_BYTES];
static uint16_t image[128*128], background[128*128];
static uint32_t symbols[CLS_ICON_MAX][20];
static unsigned edges, maxfreq;
static uint64_t stamp;
static void signal_edge(uint64_t ns,unsigned hz)
{
    assert(ns>=stamp);
    stamp=ns; edges++;
    if (hz>maxfreq) maxfreq=hz;
}
static void reset_time(void) { stamp=edges=maxfreq=0; }
static void run_ms(unsigned ms,unsigned keys)
{
    while (ms) {
        unsigned step=ms>=2?2:1;
        cls_run_us(step*1000,keys,signal_edge);
        ms-=step;
        assert(s_spl ? !s_spl->s.illegal : !s_c->s.illegal);
    }
}
static void tap(unsigned keys) { run_ms(170,keys); run_ms(580,0); }
static void boot(unsigned k)
{
    run_ms(k==CLS_NIKKO ? 2000:2200,0);
    if (k==CLS_NIKKO) for (int i=0;i<7;i++) tap(4);
    else if (k==CLS_TWINS) { tap(2); tap(7); tap(2); }
    else if (k==CLS_AP8 || k==CLS_PRINCE) {
        for (int i=0;i<(k==CLS_AP8?4:3);i++) tap(2);
    } else {
        tap(2); tap(2);
        if (k==CLS_AP2) { run_ms(1800,0); tap(2); tap(4); tap(5); tap(1); tap(4); }
        else { run_ms(2700,0); tap(4); tap(4); }
    }
}
static void matrix(unsigned k)
{
    /* Ordered CRCs from the labelled cells of each reference glass. */
    const uint32_t pixel[]={0xe4bc484d,0xe4bc484d,0x141a838b,0xafbf7923,0xafbf7923,0xa6ec739f,0xfd6efa44};
    const uint32_t icon[]={0x2feca259,0x2feca259,0x91e85e25,0x5b181c03,0x5b181c03,0x59fd6605,0};
    const VpGlass *g=k==CLS_NIKKO?NULL:vp_layout(k);
    uint16_t map[640]; uint8_t used[640]={0}; int n=0;
    for (int y=0;y<(g?16:20);y++) for (int x=0;x<(g?g->width:32);x++) {
        int v=g?vp_wire(g,x,y):4*vp_nikko(x,y)+(x&3);
        if (v<0) continue;
        assert(v<(g?512:640) && !used[v]); used[v]=1; map[n++]=v;
    }
    assert(cls_crc32(map,n*2)==pixel[k-CLS_GYA]);
    if (g) for (int i=0;i<g->count;i++) {
        unsigned b=g->lamp[i].bit; assert(b<512 && !used[b]); used[b]=2;
    }
    n=0;
    for (int i=0;i<512;i++) if (used[i]==2) map[n++]=i;
    assert(cls_crc32(map,n*2)==icon[k-CLS_GYA]);
    int16_t cells[CLS_ICON_MAX][4];
    assert(n==cls_icon_cells(cells));
    uint8_t occupied[128*128]={0};
    for (int i=0;i<n;i++) {
        int x=cells[i][0],y=cells[i][1],w=cells[i][2],h=cells[i][3],ink=0;
        assert(x>=0 && y>=0 && x+w<=128 && y+h<=128);
        for (int a=0;a<h;a++) for (int b=0;b<w;b++) {
            assert(!occupied[(y+a)*128+x+b]++);
            ink+=cls_icon_px(i,b,a);
        }
        bool arrow=k==CLS_TWINS && (i==0 || i==4 || i==5 || i==9);
        assert(arrow ? ink==0 : ink>0 && ink<w*h);
    }
    assert(vp_touch(k,-1,-1,240)==0);
    for (int side=240;side<=480;side+=240) {
        unsigned mid=side/2;
        assert(!vp_touch(k,mid,mid,side));
        assert(!vp_touch(k,side,0,side));
        /* left, right, up, down then the native line for A, B, C */
        static const uint8_t actions[][7]={
            {0,0,0,0,2,4,8}, {5,1,5,1,2,4,8}, {5,1,5,1,2,4,8},
            {1,4,1,4,16,32,6}, {1,4,1,4,16,32,4}, {1,4,3,6,4,16,1}, {0,0,0,0,64,32,16}
        };
        const uint8_t *p=actions[k-CLS_GYA];
        assert(vp_touch_enabled(k)==(k!=CLS_NIKKO && k!=CLS_GYA));
        assert(vp_touch(k,0,mid,side)==p[0] && vp_touch(k,side-1,mid,side)==p[1]);
        assert(vp_touch(k,mid,0,side)==p[2] && vp_touch(k,mid,side-1,side)==p[3]);
        for (int j=0;j<3;j++) {
            unsigned key=1u<<j;
            VpKeys test={0};
            if (g) {
                assert(vp_buttons(&test,k,key,24000)==p[4+j]);
                assert(vp_buttons(&test,k,0,2000)==p[4+j]);
                vp_buttons(&test,k,0,150000);
                assert(!vp_buttons(&test,k,0,2000));
            } else assert(map_keys(key)==p[4+j]);
        }
        if (k==CLS_TWINS) {
            assert(vp_pins(k,p[0])==2 && vp_pins(k,p[1])==4);
            assert(vp_pins(k,p[2])==6 && vp_pins(k,p[3])==12);
#if CONFIG_TAMANEST_BOARD_LCD154
            assert(vp_pins(k,vp_action(k,3))==6);
#else
            assert(vp_pins(k,vp_action(k,3))==8);
#endif
            assert(vp_pins(k,vp_action(k,5))==2 && vp_pins(k,vp_action(k,6))==12);
            assert(vp_pins(k,vp_action(k,7))==8);
        }
        if (k==CLS_CAT || k==CLS_AP2) assert(vp_pins(k,vp_action(k,5))==16);
        if (k==CLS_AP8 || k==CLS_PRINCE) assert(vp_pins(k,vp_action(k,5))==8);
        VpTouch h={0};
        assert(vp_touch_sample(&h,k,true,0,mid,side,false,2000)==p[0]);
        assert(!vp_touch_sample(&h,k,true,0,mid,side,true,6000));
        assert(!vp_touch_sample(&h,k,true,0,mid,side,false,50000));
        assert(!vp_touch_sample(&h,k,false,0,0,side,false,75000));
        assert(vp_touch_sample(&h,k,true,side-1,mid,side,false,82000)==p[1]);
        assert(vp_touch_hold(&h,0,90000)==p[1]);
        assert(!vp_touch_hold(&h,0,124000));
    }
    if (!g) return;
    for (unsigned i=1;i<=7;i++) {
        VpKeys b={0};
        if (k!=CLS_GYA) assert(!vp_buttons(&b,k,i&-i,14000));
        uint8_t pins=vp_pins(k,vp_action(k,i));
        assert(vp_buttons(&b,k,i,38000)==pins);
        if (k==CLS_AP8 || k==CLS_PRINCE) {
            assert(vp_buttons(&b,k,0,54000)==pins);
            assert(vp_buttons(&b,k,0,92000)==pins);
        } else vp_buttons(&b,k,0,82000);
        assert(!vp_buttons(&b,k,0,2000));
    }
    if (vp_touch_enabled(k)) {
        VpKeys b={0};
        unsigned key=vp_touch(k,479,240,480);
        VpKeys resting={0};
        for (unsigned t=0;t<750;t+=2) {
            unsigned pins=vp_buttons(&resting,k,128|key,2000);
            if (!t || k==CLS_TWINS) assert(pins==vp_pins(k,key));
            else if (t>=136) assert(!pins);
        }
        assert(vp_buttons(&resting,k,2,24000)==vp_pins(k,2));
        assert(vp_buttons(&b,k,128|key,4000)==vp_pins(k,key));
        /* Confirm must win over a stretched directional touch. */
        assert(vp_buttons(&b,k,2,23000)==vp_pins(k,2));
        assert(vp_buttons(&b,k,128|key,2000)==vp_pins(k,key));
        if (k==CLS_AP8 || k==CLS_PRINCE) {
            assert(vp_buttons(&b,k,0,118000)==vp_pins(k,key));
            assert(vp_buttons(&b,k,0,16000)==vp_pins(k,key));
            assert(!vp_buttons(&b,k,0,2000));
            /* Physical A or right touch, followed by a quick confirm. */
            for (unsigned i=0;i<2;i++) {
                VpScan s={0};
                unsigned next=i ? 128|key : 1;
                assert(vp_scan(&s,k,next,24000,true)==vp_pins(k,key));
                assert(vp_scan(&s,k,2,32000,false)==vp_pins(k,key));
                assert(vp_scan(&s,k,0,80000,false)==vp_pins(k,key));
                assert(!vp_scan(&s,k,0,36000,false));
                VpScan cancel=s,timeout=s;
                assert(vp_scan(&cancel,k,4,24000,false)==vp_pins(k,5));
                assert(!cancel.confirm && !cancel.follow_us);
                assert(!vp_scan(&timeout,k,0,551000,false));
                assert(!vp_scan(&timeout,k,0,24000,true));
                assert(vp_scan(&s,k,0,24000,true)==vp_pins(k,2));
                assert(!s.confirm && !s.follow_us);
            }
        }
    }
}
static void screen(unsigned k)
{
    int w=0,h=0;
    uint8_t dots[1600];
    cls_force_picture(); assert(cls_picture(image)); assert(!cls_picture(image));
    assert(cls_has_pet() && cls_dots(dots,sizeof dots,&w,&h));
    assert(h==(k==CLS_NIKKO?20:16) && w>=28 && w<=32);
    assert(!cls_dots(dots,w*h-1,&w,&h));
    cls_set_palette((uint16_t[]){0xabc0,0x737c,0x3456,0x2122});
    cls_set_skin(background,NULL,NULL);
    if (s_spl) cls_set_skin_icons20((const uint32_t (*)[20])symbols);
    cls_set_keyed(true);
    assert(cls_picture(image)); assert(!cls_picture(image));
    cls_skin_icons_off(true); assert(cls_picture(image));
    cls_set_keyed(false); cls_set_skin(NULL,NULL,NULL); cls_set_skin_icons20(NULL);
    cls_skin_icons_off(false); cls_set_palette(NULL);
    assert(cls_picture(image));
}
static void frame_test(void)
{
    static uint16_t panel[128*128],ref[128*128];
    uint8_t saved[160];
    uint8_t *v=s_spl?s_spl->s.lcd:s_c->s.vram;
    uint8_t *ctl=s_spl?s_spl->s.io+10:s_c->s.io+0x71;
    int len=s_spl?64:160;
    uint8_t mode=*ctl;
    uint64_t t=s_us;
    int lo,hi;
    memcpy(saved,v,len);
    *ctl=s_spl?4:0;
    for (unsigned keyed=0;keyed<2;keyed++) {
        cls_set_keyed(keyed);
        s_us=UINT32_MAX-15000u; /* cross the low-word wrap */
        memset(v,3,len);
        cls_force_picture();
        assert(cls_vp_frame(image,&lo,&hi) && lo==0 && hi==128);
        memcpy(panel,image,sizeof image);
        /* A short erase followed by the same figure must never reach the panel. */
        memset(v,0,len);
        for (int j=0;j<20;j++) {
            s_us+=2000;
            assert(!cls_vp_frame(image,&lo,&hi));
        }
        memset(v,3,len);s_us+=2000;
        assert(!cls_vp_frame(image,&lo,&hi));
        if (s_ci->kind==CLS_PRINCE || s_ci->kind==CLS_AP8) {
            /* Retain the old picture across long redraws, even if the
             * first part has more than three non-zero bytes. */
            uint8_t stopped=s_spl->s.stopped;
            s_spl->s.stopped=0;
            for (int j=0;j<106;j++) {
                s_us+=2000;
                v[j%64]=(uint8_t)(4+j);
                assert(!cls_vp_frame(image,&lo,&hi));
                assert(!memcmp(image,panel,sizeof image));
            }
            s_us+=12000;
            assert(cls_vp_frame(image,&lo,&hi));
            memcpy(panel+lo*128,image+lo*128,(hi-lo)*128*sizeof *image);
            cls_force_picture();
            assert(cls_picture(ref) && !memcmp(panel,ref,sizeof ref));
            s_spl->s.stopped=stopped;
        }
        uint32_t seed=535;
        for (unsigned i=0;i<256;i++) {
            seed=seed*1664525u+1013904223u;
            unsigned a=(seed>>8)%len;
            v[a]^=1u<<(i%(s_spl?8:4));
            s_us+=2000;
            bool ready=cls_vp_frame(image,&lo,&hi);
            if (!ready) {s_us+=140000;ready=cls_vp_frame(image,&lo,&hi);}
            if (ready) {
                assert(lo>=0 && hi>lo && hi<=128);
                memcpy(panel+lo*128,image+lo*128,(hi-lo)*128*sizeof *image);
            }
            cls_force_picture();
            assert(cls_picture(ref));
            assert(!memcmp(panel,ref,sizeof ref));
        }
    }
    *ctl=mode;memcpy(v,saved,len);s_us=t;
    memset(&s_vpstage,0,sizeof s_vpstage);
    cls_set_keyed(false);
    cls_force_picture();
}


static void save_test(unsigned k)
{
    const char *p="slot.sav";
    run_ms(150,0); assert(cls_snapshot() && cls_write_snapshot(p));
    uint32_t len=s_spl?sizeof(SplState):sizeof(ep_state);
    void *state=s_spl?(void*)&s_spl->s:(void*)&s_c->s;
    uint32_t expected=cls_crc32(state,len);
    run_ms(310,0);
    assert(cls_load(p)); reset_time();
    assert(cls_crc32(state,len)==expected);
    FILE *f=fopen(p,"r+b"); assert(f && !fseek(f,24,SEEK_SET));
    int b=fgetc(f); assert(b!=EOF && !fseek(f,24,SEEK_SET)); fputc(b^1,f); fclose(f);
    assert(!cls_load(p) && cls_crc32(state,len)==expected);
    assert(cls_snapshot() && cls_write_snapshot(p));
    f=fopen(p,"r+b"); assert(f && !fseek(f,8,SEEK_SET));
    b=fgetc(f); assert(b!=EOF && !fseek(f,8,SEEK_SET)); fputc(b^1,f); fclose(f);
    assert(!cls_load(p) && cls_crc32(state,len)==expected);
    f=fopen(p,"wb"); assert(f); fclose(f);
    assert(!cls_load(p) && cls_crc32(state,len)==expected);
    remove(p);
    screen(k);
}
static void clocks(void)
{
    int now,was=-1;
    static const int h[]={0,1,9,10,11,12,13,18,22,23};
    for (unsigned i=0;i<sizeof h/sizeof *h;i++) {
        int t=h[i]*3600+3598;
        cls_clock_set(t);
        assert(cls_clock_get(&now) && now==t);
        run_ms(2500,0);
        assert(cls_clock_get(&now));
        if (now!=(t+2)%86400 && now!=(t+3)%86400)
            fprintf(stderr,"kind %d hour %d -> %d\n",s_ci->kind,h[i],now);
        assert(now==(t+2)%86400 || now==(t+3)%86400);
    }
    cls_clock_follow_reset();
    bool sync=false;
    for (int i=0;i<6;i++) {
        run_ms(1000,0);
        if (cls_clock_follow(43561+i,&was)) { sync=true; break; }
    }
    assert(sync && was>=0);
}
static void idle(void)
{
    /* Emulate the same time once in board quanta, then in 250 ms wakeups. */
    if (s_spl) {
        SplCore a=*s_spl,b=*s_spl;
        for (int i=0;i<30000;i++) spl_run(&a,2000,0,0,NULL);
        for (int i=0;i<240;i++) spl_run(&b,250000,0,0,NULL);
        assert(!memcmp(&a.s,&b.s,sizeof a.s));
    } else {
        ep_cpu a=*s_c; uint64_t u=s_us;
        run_ms(60000,0); ep_state expect=s_c->s;
        s_us=u; *s_c=a; reset_time();
        for (int i=0;i<240;i++) cls_run_us(250000,0,NULL);
        assert(!memcmp(&expect,&s_c->s,sizeof expect));
    }
}
static void care(unsigned k)
{
    int h,p,c,n;
    assert(cls_snapshot());
    if (k==CLS_NIKKO) {
        assert(cls_ez_tools()==0 && !cls_care(&h,&p,&c,&n));
        return;
    }
    assert(cls_ez_tools()==CLS_EZ_CARE);
    assert(cls_pet_age()>=0);
    assert(cls_care(&h,&p,&c,&n));
    assert(h>=0 && c==-1);
    SplState before=s_spl->s;
    int result=cls_ez(CLS_EZC_CARE,NULL);
    if (result!=1) fprintf(stderr,"care %d at %x returned %d, %02x %02x %02x %02x\n",
        k,before.pc,result,before.ram[2],before.ram[9],before.ram[64],before.ram[65]);
    assert(result==1 && !cls_ez(CLS_EZC_GROW,NULL));
    assert(cls_care(&h,&p,&c,&n) && h==n*2 && p==(k==CLS_TWINS ? -1 : n*2));
    const uint8_t *a=(const uint8_t *)&before,*b=(const uint8_t *)&s_spl->s;
    int changed=0;
    for (size_t i=0;i<sizeof before;i++) changed+=a[i]!=b[i];
    assert(changed<=2);
    run_ms(3000,0);
    assert(cls_care(&h,&p,&c,&n) && h==n*2 && p==(k==CLS_TWINS ? -1 : n*2));
    s_spl->s=before;
}

static void back_test(void)
{
    VpBack p={0};
    const int64_t hold=2000000;
    assert(!vp_game_keys(&p,4,true,10000,hold));
    assert(vp_game_keys(&p,0,true,24000,hold)==4);
    assert(vp_game_keys(&p,0,true,60000,hold)==4);
    assert(!vp_game_keys(&p,0,true,120000,hold));
    assert(!vp_game_keys(&p,4,true,200000,hold));
    assert(!vp_game_keys(&p,4,true,2200000,hold));
    assert(!vp_game_keys(&p,0,true,2200001,hold));
    assert(vp_game_keys(&p,4,false,2400000,hold)==4);
    assert(vp_game_keys(&p,4,true,2440000,hold)==4);
    assert(!vp_game_keys(&p,0,true,2480000,hold));
    assert(vp_game_keys(&p,5,true,2600000,hold)==5);
    assert(vp_game_keys(&p,4,true,2640000,hold)==5);
    assert(!vp_game_keys(&p,0,true,2700000,hold));
    assert(!vp_game_keys(&p,4,true,2800000,hold));
    assert(vp_game_keys(&p,0,true,2820000,hold)==4);
    assert(vp_game_keys(&p,1,true,2840000,hold)==1);
    assert(!vp_game_keys(&p,0,true,2850000,hold));
}
/* Optional test with a local stock ROM. Open food with short taps,
 * select a meal, wait until the food menu returns, then leave it with C.
 * No graphics, ROM, or save data needed in the repository. */
static void feeding(unsigned k)
{
    cls_reset();reset_time();
    boot(k);
    run_ms(330200,0);
    for (int j=0;j<3;j++) {
        run_ms(32,j<2?1:2); /* physical A, A, B */
        run_ms(718,0);
    }
    int lo,hi;
    cls_force_picture();
    assert(cls_vp_frame(image,&lo,&hi));
    const VpGlass *g=vp_layout(k);
    const unsigned bit=g->lamp[1].bit;
    assert(s_spl->s.lcd[bit>>3]&(1u<<(bit&7)));
    uint8_t *food=s_spl->s.data+(k==CLS_PRINCE?0x52:0x47);
    unsigned initial=*food,frames=0,last=0;
    for (unsigned ms=2;ms<=7800;ms+=2) {
        run_ms(2,ms<=32?2:0);
        if (!cls_vp_frame(image,&lo,&hi)) continue;
        assert(!frames || ms-last>=300);
        frames++;
        last=ms;
    }
    assert(frames==7 && *food==initial+1 && !s_spl->s.stopped);
    VpBack back={0};
    for (int ms=0;ms<1000;ms+=2) {
        uint8_t raw=vp_game_keys(&back,ms<32?4:0,true,ms*1000,2000000);
        run_ms(2,raw);
    }
    assert(s_spl->s.stopped && *food==initial+1);
    printf("A A B B meal + C, %u complete poses including return to menu, game still active\n",frames);
}
static void check(unsigned k,const char *path)
{
    const ClsInfo *ci=NULL;
    for (int i=0;i<cls_known_count();i++) if (cls_known(i)->kind==k) ci=cls_known(i);
    assert(ci);
    if (path) {
        FILE *f=fopen(path,"rb"); assert(f);
        assert(fread(cart,1,ci->size,f)==ci->size && fgetc(f)==EOF); fclose(f);
        assert(cls_identify_file("renamed.bin",cls_crc32(cart,ci->size),
                cls_fnv_add(0x811c9dc5,cart,ci->size),ci->size,-1)==ci);
    }
    assert(cls_open(ci,cart)); reset_time();
    assert(!cls_dm_status() && !cls_friends_link() && !cls_has_bump());
    assert(!cls_ez(CLS_EZC_GROW,NULL));
    matrix(k);
    frame_test();
    if (path) {
        boot(k);
        run_ms(75000,0);
        printf("%s boot + input, %u audio transitions, max %u Hz\n",ci->name,edges,maxfreq);
        assert(edges && maxfreq>0 && maxfreq<8000);
        run_ms(255000,0);
        if (k==CLS_GYA || k==CLS_CAT) { tap(2); run_ms(4500,0); }
        care(k);
        clocks();
        idle();
    } else if (s_spl) {
        run_ms(1000,0);
        assert(cls_screen_on() && edges>=2 && !s_spl->s.illegal);
    } else s_c->s.io[0x71]=0;
    if (!path && !s_spl) screen(k); else save_test(k);
    if (path && (k==CLS_PRINCE || k==CLS_AP8)) feeding(k);
    if (k==CLS_PRINCE) {
        cls_prince_chinese(true);
        cls_reset(); reset_time();
        run_ms(3000,0);
        assert(s_spl->s.pullup==62);
        assert(cls_snapshot() && cls_write_snapshot("language.sav"));
        cls_prince_chinese(false); cls_reset(); assert(s_spl->s.pullup==60);
        assert(cls_load("language.sav") && s_spl->s.pullup==62);
        remove("language.sav");
    }
    cls_reset(); reset_time();
    if (path) {
        for (unsigned i=0;i<250;i++) {
            run_ms(100,(i*37)%8);
            run_ms(120,0);
            cls_picture(image);
        }
    }
    cls_close();
}
/* One microsecond never fits a complete loop at these clocks. Use that
 * single-instruction path as the oracle for folding at arbitrary deadlines. */
static void cpu_test(void)
{
    static const uint8_t program[][8]={
        {0xa9,8,0x25,0xd1,0xd0,0xfa,0xea,0xea},
        {0xa5,0x90,0xd0,0xfc,0xea,0xea,0xea,0xea},
        {0xa5,0x82,0xc5,0xb4,0xf0,0xfa,0xea,0xea},
        {0xca,0xd0,0xfd,0x4c,0,0x80,0xea,0xea},
        {0xe8,0xd0,0xfd,0x4c,0,0x80,0xea,0xea},
        {0x85,0x7f,0xca,0xd0,0xfb,0x4c,0,0x80}
    };
    for (unsigned k=0;k<6;k++) {
        memset(cart,0xea,sizeof cart);
        memcpy(cart,program[k],8);
        cart[0x7ffc]=0; cart[0x7ffd]=0x80;
        cart[0x7ffa]=0; cart[0x7ffb]=0x81;
        cart[0x100]=0x40; /* RTI */
        for (unsigned h=0;h<4;h++) {
            unsigned clock=(unsigned[]){360000,500000,560000,1100000}[h];
            SplCore a,b;
            spl_reset(&a,cart,clock,255);
            a.s.sp=255;
            a.s.ram[0x51]=8;a.s.ram[0x10]=1;a.s.x=250;
            a.s.io[9]=0x93;
            a.s.io[10]=0x34;
            a.s.io[11]=17;
            a.s.io[12]=5;
            a.s.half=clock*17;
            a.s.fast=clock*3;
            b=a;
            for (int j=1;j<=80;j++) {
                unsigned n=1+(j*509u)%3793;
                spl_run(&a,n,0,0,NULL);
                for (unsigned i=0;i<n;i++) spl_run(&b,1,0,0,NULL);
                assert(!a.s.illegal && !memcmp(&a.s,&b.s,sizeof a.s));
            }
        }
    }
}


int main(int argc,char **argv)
{
    back_test();
    cpu_test();
    memset(cart,0,sizeof cart);
    setbuf(stdout,NULL);
    assert(argc==1 || argc==8);
    /* Synthetic firmware: prescaler 6, pulse, LCD on, then CPU STOP.
       The crystal wakes RESET via the 2 Hz source. No commercial code. */
    const uint8_t probe[]={0xa2,0xff,0x9a,0xa9,6,0x85,0x7c,0xa9,9,0x85,0x7b,
        0xa9,0xc0,0x85,0x72,0xa9,0x34,0x85,0x7a,0xa9,0x81,0x85,0x79,
        0xa9,0xac,0x85,0x7a};
    memcpy(cart,probe,sizeof probe); cart[0x7ffd]=0x80;
    for (unsigned k=CLS_GYA;k<=CLS_NIKKO;k++) check(k,argc>1?argv[1+k-CLS_GYA]:NULL);
    puts("R82 profiles, touch, complete frames, LCD glass, timing and state checks OK");
}
