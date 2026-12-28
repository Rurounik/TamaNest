// SPDX-License-Identifier: GPL-3.0-or-later
/* Use real item pages. Counting non-white pixels alone also accepts
 * a garbled word. Check every glyph and both sides of the item frame. */
static unsigned label_total,label_repairs;

static void label_page(unsigned record,unsigned name,unsigned xy)
{
    static uint16_t frame[TGZ_W*TGZ_H],again[TGZ_W*TGZ_H];
    const TgzState before=game.s;
    const uint8_t *data=rom+0x30000+record;
    unsigned id=data[name],x=data[xy],y=data[xy+1];
    const uint8_t *e=rom+0x218000+4*id;
    unsigned addr=0x218000u+((e[0]+256*e[1])&32767u)+(e[2]+256*e[3])*32768u;
    CHECK(addr+4<TGZ_ROM_BYTES && game.s.ram[0x47e]==0x95);
    unsigned w=rom[addr],h=rom[addr+2];
    addr+=4;
    memcpy(frame,before.fb,sizeof frame);
    tgz_present_labels(&game,frame);
    CHECK(!memcmp(&game.s,&before,sizeof before));
    memcpy(again,frame,sizeof again);
    tgz_present_labels(&game,again);
    CHECK(!memcmp(frame,again,sizeof frame));

    /* FNV-1a of the visually verified ink masks, independent of the
     * production row reader, glyph insertion and bank boundary logic. */
    uint32_t ink=2166136261u,expected_ink=0;
    switch (id) {
    case 0x9b: x=76; w=80; expected_ink=0xf51ad9cf; break;
    case 0x9a: x=98; w=56; expected_ink=0xa778cc35; break;
    case 0x91: x=49; w=61; expected_ink=0x215c8eec; break;
    case 0xa8: expected_ink=0x2150010e; break;
    case 0xb6: expected_ink=0x047da473; break;
    case 0xba: expected_ink=0x54effb3f; break;
    }
    CHECK(w && h && x+w<=156 && y+h<=104);
    CHECK(!!memcmp(frame,before.fb,sizeof frame)==!!expected_ink);
    for (unsigned j=0;j<h;j++) {
        const uint16_t *row=frame+(y+j)*TGZ_W;
        const uint16_t *edge=frame+(54+((y+j)&1))*TGZ_W;
        CHECK(!memcmp(row,edge,4*sizeof *row));
        CHECK(!memcmp(row+156,edge+156,4*sizeof *row));
        CHECK(row[155]==0xffff);
        if ((addr&32767)+w*3/2>=32768) addr=(addr|32767)+1;
        CHECK(addr+w*3/2<=TGZ_ROM_BYTES);
        for (unsigned i=0;i<w;i++) {
            uint16_t c=row[x+i];
            CHECK(!c || c==0xffff);
            ink=(ink^(!c))*16777619u;
            /* Black and white use identical nibbles. Check the full
             * outer byte of each packed pixel against the source. */
            if (!expected_ink) CHECK(c==257u*rom[addr+3*(i/2)+2*(i&1)]);
        }
        addr+=w*3/2;
    }
    if (expected_ink) {
        CHECK(ink==expected_ink);
        label_repairs++;
        /* A partially overwritten word must never redraw over a dialog. */
        memcpy(again,before.fb,sizeof again);
        unsigned p=(y+h-1)*TGZ_W+data[xy];
        again[p]=0xf81f;
        tgz_present_labels(&game,again);
        CHECK(again[p]==0xf81f);
        again[p]=before.fb[p];
        CHECK(!memcmp(again,before.fb,sizeof again));
    }
    label_total++;
}

static void label_keys(const char *keys)
{
    for (;*keys;keys++) tap(*keys=='a'?1:2,130,420);
}

/* Sweep the third sample of A across the gift list's empty button poll.
 * Stop just before LDA $05e0, then vary only the timer phase. */
static void gift_scroll_check(void)
{
    const Tgz first=game;
    TgzState *s=&game.s;
    for (int i=0;i<100000;i++) {
        if (!s->budget && !s->in_irq && s->ram[0x32]==10 && s->pc==0x609c && !s->ram[0x5e0]) break;
        tgz_run(&game,1,0);
    }
    CHECK(!game.fault && s->pc==0x609c && s->ram[0x32]==10 && !s->ram[0xa8]);
    const Tgz poll=game;
    for (int phase=1;phase<=42;phase++) {
        game=poll;
        s->ram[0x5e1]=0;
        s->ram[0x5e3]=1;
        s->ram[0x5e4]=2;
        s->timer=phase;
        s->key_tick=0;
        tap(1,130,730);
        CHECK(s->ram[0xa8]==1 && !s->ram[0x5e1]);
    }
    game=first;
    puts("Send > Goods advanced exactly one item at all 42 key scan offsets.");
}

static void label_checks(const Tgz *sleeping)
{
    game=*sleeping;
    tap(1,140,350);
    const Tgz home=game;
    static const struct {
        const char *path;
        unsigned first,count;
    } meals[]={{"aabb",0x80ee,5},{"aabab",0x813f,6},
               {"aabaab",0x81a0,2},{"aabaaab",0x81c1,4}};
    for (unsigned menu=0;menu<4;menu++) {
        game=home;
        label_keys(meals[menu].path);
        if (menu>=2) { tap(0,0,9000); tap(2,130,6000); }
        else tap(0,0,1200);
        for (unsigned i=0;i<meals[menu].count;i++) {
            if (i) tap(1,140,750);
            label_page(meals[menu].first+16*i,7,10);
        }
    }
    game=home;
    label_keys("aaaabb");
    tap(0,0,2000);
    const Tgz farm=game;
    label_keys("aab");
    tap(0,0,800);
    for (unsigned i=0;i<6;i++) {
        if (i) tap(1,140,750);
        label_page(0x8273+8*i,0,6);
    }
    game=farm;
    /* Set up six ripe plots. Let the ROM harvest, populate the box,
     * sell the last stock and skip empty slots on its own. */
    uint8_t *r=game.s.ram;
    for (unsigned i=0;i<6;i++) { r[0x4a8+i]=0x60+i; r[0x4b1+i]=255; }
    tap(2,130,17500);
    label_keys("aaab");
    tap(0,0,900);
    for (unsigned i=0;i<6;i++) {
        if (i) tap(1,140,750);
        CHECK(!r[0x4a8+i] && r[0x4a2+i] && r[0xaa]==i);
        label_page(0x8243+8*i,3,6);
    }
    unsigned price=140*r[0x4a7];
    label_keys("bab");
    tap(0,0,7000);
    CHECK(!r[0x4a7] && r[0xaa]==0);
    CHECK(100u*(10*(r[0x498]>>4)+(r[0x498]&15))+10*(r[0x497]>>4)+(r[0x497]&15)==1000+price);
    label_page(0x8243,3,6);
    for (unsigned menu=0;menu<3;menu++) {
        game=home;
        memset(game.s.ram+0x4c0,3,31);
        if (!menu) { label_keys("aaaabaaab"); tap(0,0,10000); }
        if (menu==1) { label_keys("aaaaaaab"); tap(0,0,2000); }
        if (menu==2) {
            label_keys("aaaaabab"); tap(0,0,1000);
            label_keys("bab"); tap(0,0,1000);
            gift_scroll_check();
        }
        for (unsigned i=0;i<(menu?31u:20u);i++) {
            /* This cadence hits the empty poll between Book and Skate
             * in Send > Goods. One tap must advance exactly one record. */
            if (i) tap(1,130,730);
            if (menu==2) CHECK(game.s.ram[0xa8]==i);
            label_page(0x87b5+14*i,4,7);
        }
    }
    CHECK(label_total==112 && label_repairs==11);
    puts("60 distinct labels on 112 pages passed, including harvest, sale, inventory and gifts.");
}
