// SPDX-License-Identifier: GPL-3.0-or-later
/* $5a87 in program bank 9 maps the pet's stage and variant to an object
 * group in $049f. Validate it against the cartridge's two family tables.
 * The active object survives a trip to a shop or a saved settings page. */
bool tgz_has_pet(const Tgz *m)
{
    const uint8_t *r=m->s.ram;
    return r[0x457]>=1 && r[0x457]<=4 && r[0x49f]!=0 &&
        memchr(m->rom[3]+0x8a40,r[0x49f],30)!=NULL;
}

/* Decode one row. The high bit selects repeat vs literal, index 0
 * leaves the background untouched. The palette stores RGB444 left
 * aligned. Discard a malformed thumbnail without touching the save. */
static unsigned rle_line(const Tgz *m, unsigned bank, unsigned addr, unsigned pal,
                         unsigned width, uint16_t *sprite)
{
    if (bank>=128 || addr<0x8000 || addr>=0x10000 || pal<0x4000 || pal>0x7f00 || !width) return 0;
    const uint8_t *src=m->rom[bank>>1]+((bank&1)<<15)+(addr&32767);
    const uint8_t *col=m->rom[11>>2]+((11&3)<<14)+(pal-0x4000);
    unsigned at=0,x=0;
    while (x<width) {
        if (addr+at>=0x10000) return 0;
        unsigned op=src[at++], count=op&127;
        bool repeat=(op&128)!=0;
        unsigned next=at+(repeat?1:count);
        if (!count || x+count>width || next>255 || addr+next>0x10000) return 0;
        if (repeat && !src[at]) { x+=count; at=next; continue; }
        for (unsigned j=0;j<count;j++,x++) {
            unsigned index=src[at+(repeat?0:j)];
            if (!index) continue;
            unsigned offset=(uint8_t)(index<<1);
            sprite[x]=rgb444(((unsigned)col[offset]<<4)|(col[offset+1]>>4));
        }
        at=next;
    }
    return at;
}

bool tgz_pet(const Tgz *m,uint16_t *pixels,uint16_t key,uint8_t *width,uint8_t *height)
{
    if (!pixels || !width || !height || !tgz_has_pet(m)) return false;
    /* Resolve the neutral walking pose just like $45f3. All groups have
     * frame $12. Some later forms select a different palette. */
    const uint8_t *table=m->rom[3];
    const uint8_t *group=table+0xa96e + 3*m->s.ram[0x49f];
    unsigned slot=pair(group)+4*0x12;
    if (slot<0x8000 || slot>0xfffc || group[2]>=20) return false;
    unsigned bank=pair(table+slot+2),addr=pair(table+slot);
    unsigned pal=pair(m->rom[2]+0xead2+2*group[2]);
    if (bank>=128 || addr<0x8000 || addr>0xfffd) return false;
    const uint8_t *size=m->rom[bank>>1]+((bank&1)<<15)+(addr&32767);
    unsigned w=size[0],h=size[1];
    if (w<8 || h<8 || w>64 || h>64) return false;
    addr+=2;
    int l=w,t=h,b=0,r=0;
    for (int y=0;y<(int)h;y++) {
        uint16_t *dest=pixels+y*w;
        for (int x=0;x<(int)w;x++) dest[x]=key;
        unsigned n=rle_line(m,bank,addr,pal,w,dest);
        if (!n) return false;
        addr+=n;
        for (int x=0;x<(int)w;x++) if (dest[x]!=key) {
            if (x<l) l=x;
            if (y<t) t=y;
            if (x>=r) r=x+1;
            b=y+1;
        }
    }
    if (r-l<8 || b-t<8) return false;
    *width=r-l;
    *height=b-t;
    for (int y=t;y<b;y++) memmove(pixels+(y-t)*(r-l),pixels+y*w+l,2*(r-l));
    return true;
}

#ifndef TGZ_REFERENCE
/* The ROM counts draws in some animations. Fast Video must charge the
 * original instruction time, including subroutine calls and both sides
 * of bank rollover. Keep stack writes even after the simulated RTS.
 * No shortcut may cross the caller's deadline, an RTC or a FIFO IRQ. */
static int video_step(Tgz *m)
{
    TgzState *s=&m->s;
    uint8_t *r=s->ram;
    if (r[0x32]!=11 || s->in_irq || (P&FD) || S<4) return 0;
    uint8_t *top=r+256+S;
    if (PC==0x43f1) {
        /* Start the object scan for one row. */
        if (!block_fits(m,14)) return 0;
        push16(m,0x43f3);
        r[0x47f]=r[0x478]=0;
        PC=0x4408;
        return 14;
    }
    if (PC==0x43f7) {
        if (!block_fits(m,16)) return 0;
        A=++r[0x479];
        compare(m,A,82);
        PC=A<82?0x43ee:0x4401;
        return A<82?16:14;
    }
    if (PC==0x442b) {
        /* Call the row decoder and switch its data bank. */
        if (!block_fits(m,34)) return 0;
        push16(m,0x442d);
        r[0x34]=r[0x47c];
        r[0x35]=r[0x47d];
        r[0x442]=0;
        r[0x443]=A=r[0x475];
        Y=nz(m,0);
        PC=0x425d;
        return 34;
    }
    if (PC==0x442e) {
        if (!block_fits(m,27)) return 0;
        r[0x47f]+=4;
        A=r[0x478];
        P&=~FC;
        adc(m,6);
        r[0x478]=A;
        PC=0x4408;
        return 27;
    }
    if (PC==0x4428) {
        /* JSR $41a6. Negative origins use a separate clipped path. */
        unsigned i=r[0x478], off=r[0x47f];
        if (i>246 || off>176 || r[0x74c+off]>=TGZ_W || !block_fits(m,137)) return 0;
        const uint8_t *d=r+0x650+i;
        X=i;
        Y=off;
        r[0x8a]=d[0]; r[0x8b]=d[1];
        r[0x47c]=d[2]; r[0x47d]=d[3];
        r[0x8e]=d[4]; r[0x8f]=d[5];
        r[0x475]=r[0x74c+off];
        r[0x471]=r[0x74e + off];
        r[0x8c]=r[0x475]+(r[0x475]>>1);
        r[0x8d]=A=nz(m,3);
        P&=~(FV|FC);
        top[0]=0x44; top[-1]=0x2a;
        PC=0x442b;
        return 137;
    }
    if (PC==0x43ee) {
        unsigned base=pair(r+0x86), stride=pair(r+0x46d);
        unsigned bank=pair(r+0x47a);
        bool wrap=base+stride>=65536;
        int cost=172+36*wrap+69*((r[0x527]!=0)+(r[0x52c]!=0));
        if (!block_fits(m,cost)) return 0;
        if (wrap) { base=0x8000; bank++; }
        if (bank>=128 || base<0x8000) return 0;
        top[0]=0x43; top[-1]=0xf0;
        top[-2]=0x40; top[-3]=0x83;
        unsigned offset=0;
        for (int i=0;i<2;i++) {
            unsigned x=r[i?0x52c:0x527];
            if (x) {
                unsigned bytes=x+x/2;
                r[0x440]=bytes;
                r[0x441]=bytes>>8;
                offset+=bytes;
            }
        }
        r[0x47a]=bank;
        r[0x47b]=0;
        unsigned src=(base+offset)&65535;
        r[0xe5]=src;
        r[0xe6]=src>>8;
        s->dma[0][0]=src;
        s->dma[0][1]=bank;
        s->dma[1][0]=0x300;
        s->dma[1][1]=0x8000;
        r[0x58]=0; r[0x59]=3; r[0x5a]=0; r[0x5b]=0x80;
        r[0x5c]=239; r[0x5d]=0; r[0x5e]=3; r[0x5f]=0;
        dma(m);
        r[0x86]=base+stride;
        A=base>>8;
        set_flag(m,FC,((base&255)+(stride&255))>255);
        adc(m,stride>>8);
        r[0x87]=A;
        PC=0x43f1;
        return cost;
    }
    if (PC==0x43f4 && block_fits(m,75)) {
        top[0]=0x43; top[-1]=0xf6;
        s->dma[0][0]=0x300;
        s->dma[0][1]=0x8000;
        s->dma[1][0]=0xc100;
        s->dma[1][1]=0xc0;
        r[0x58]=0; r[0x59]=0xc1; r[0x5a]=0xc0; r[0x5b]=0;
        r[0x5c]=239; r[0x5d]=0; r[0x5e]=3; r[0x5f]=8;
        A=nz(m,0);
        dma(m);
        PC=0x43f7;
        return 75;
    }
    return 0;
}
#endif
