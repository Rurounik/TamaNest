// SPDX-License-Identifier: GPL-3.0-or-later
/* Nest ON R63 canvas.c adapted for Wavie's verified layer addresses.
 * The row is private until composed. Every access is re-mapped so that a
 * flash write, bank loan or interrupt between scanlines is visible. */
#define R64_RAM 0xf8000000u
#define R64_CART 0x20000000u
static inline const uint8_t *r64_map(uint32_t a,unsigned n){
    uint32_t o=a-R64_RAM;
    if(o<T18_SRAM_SIZE && n<=T18_SRAM_SIZE-o)return t18_sram+o;
    o=a-R64_CART;
    if(o>=0x800000u || (o&65535u)+n>65536u || !t18_fblk[o>>16])return NULL;
    return t18_fblk[o>>16]+(o&65535u);
}
static inline unsigned r64_byteAt(uint32_t addr){
    const uint8_t *p=r64_map(addr,1);
    return p?*p:addr-R64_CART<8388608?255:0;
}
static inline uint16_t r64_colour(const R64Window *v,unsigned i,unsigned y){
    const uint8_t *t=r64_map(v->rgb+i,1025);
    unsigned red=t?t[0]:r64_byteAt(v->rgb+i),green=t?t[512]:r64_byteAt(v->rgb+i+512);
    unsigned blue=t?t[1024]:r64_byteAt(v->rgb+i+1024);
    const uint8_t *mix=t18_sram+(v->blend-R64_RAM);
    if(y<=64 && mix[0]<=i&&i<mix[1]){
        red=(y*red+(64-y)*88)>>6;green=(y*green+(64-y)*81)>>6;
        blue=(y*blue+(64-y)*160)>>6;
    }
    return (uint16_t)(((red&248)<<8)|((green&252)<<3)|(blue>>3));
}
typedef struct {uint32_t img,flags,base,pal,stride;int x,y,w,h;} R64Sprite;
static inline R64Sprite r64_sprite(const uint8_t *item){
    R64Sprite s;
    s.img=g32(item);s.flags=g16(item+14);
    s.x=(int16_t)g16(item+4);s.y=(int16_t)g16(item+6);
    s.w=item[8];s.h=item[9];
    s.pal=g16(item+12);s.base=s.img+6+g16(item+16);
    s.stride=r64_byteAt(s.img)>>(s.flags>>15?0:1);
    return s;
}
static inline unsigned r64_sample(const R64Sprite *s,int x,int y){
    uint32_t f=s->flags;
    if(f&64){int k=x;x=y;y=k;}
    if(f&32)y=(s->h-1-y)&255;
    if(f&16)x=(s->w-1-x)&255;
    unsigned value;
    uint32_t p=s->base+y*s->stride;
    if(f&32768)value=r64_byteAt(p+x);
    else if(!y&&x<5&&(f&3072)==3072)value=0;
    else value=r64_byteAt(p+(x>>1))>>((x&1)*4)&15;
    if(f&8192){unsigned k=r64_byteAt(s->img+2);value=k?(65535-value)%k:0;}
    return value;
}
static inline bool r64_enabled(const R64Window *v,const uint8_t *p){
    return g32(p)&&(v->layout!=1||!(p[15]&64));
}
/* Only valid during an uninterrupted call. Re-read after any guest
 * code, timer or bank change, even between two rows in one picture. */
typedef struct {
    uint32_t slot[64];
    unsigned low,high;
    bool shared;
} R68Colours;
static void r64_row(R64Window *v,unsigned y,unsigned start,unsigned end,uint16_t *dest,R68Colours *colours){
    uint16_t line[128];
    uint32_t direct[4]={0};
    bool retained=false;
    const uint8_t *entries=t18_sram+(v->list-R64_RAM);
    unsigned layer=0;
    /* An opaque first layer with palette base zero has the same result
     * for pen 0 as a cleared line. Decode both pixels per byte once. */
    const uint8_t *bg=entries+4;
    if(start==0 && end==127 && *entries && r64_enabled(v,bg) &&
       !g32(bg+4) && bg[8]==128 && bg[9]==128 && !g16(bg+12) && !g16(bg+14)){
        const uint32_t image=g32(bg);
        if(r64_byteAt(image)==128){
            const uint8_t *pixels=r64_map(image+6u+g16(bg+16)+y*64u,64);
            if(pixels){
                for(unsigned x=0;x<64;x++){
                    unsigned pens=pixels[x];
                    line[x*2]=pens&15u;
                    line[x*2+1]=pens>>4;
                }
                layer=1;
            }
        }
    }
    if(!layer)memset(line+start,0,(end-start+1)*2);
    for(unsigned i=layer;i<*entries;i++){
        const uint8_t *p=entries+4+20*i;
        int dy=(int)y-(int16_t)g16(p+6);
        if(dy<0||dy>=p[9]||!r64_enabled(v,p))continue;
        /* Reject off-window columns before touching the image in PSRAM. */
        const int left=(int16_t)g16(p+4);
        if(left>(int)end || left+(int)p[8]<=(int)start)continue;
        R64Sprite s=r64_sprite(p);
        int first=(int)start>s.x?(int)start:s.x;
        int last=(int)end<s.x+s.w?(int)end:s.x+s.w-1;
        if(first>last)continue;
        if(s.flags&4096){
            retained=v->direct;
            for(int x=first;x<=last;x++){
                line[x]=dest[x];
                if(v->direct)direct[x>>5]|=1u<<(x&31);
            }
            continue;
        }
        /* Only the first five texels of the first source row have the
         * face cutout. All other rows can use the packed sprite path. */
        if(!(s.flags&(8192|64))){
            unsigned scan=s.flags&32?s.h-1-dy:dy;
            bool wide=s.flags&32768;
            uint32_t base=s.base+s.stride*scan;
            bool special=!wide && !scan && (s.flags&3072)==3072;
            const uint8_t *src=special?NULL:r64_map(base,wide?s.w:(s.w+1)/2);
            if(src){
                int step=(s.flags&16)?-1:1;
                int col=step<0?s.w-1-first+s.x:first-s.x;
                /* Packed rows, with both pens decoded from one load.
                 * Keep odd edges and the retained-pixel mask exact. */
                if(!wide && step==1 && !retained){
                    int x=first;
                    if(col&1){
                        unsigned pen=src[col>>1]>>4;
                        if(pen)line[x]=pen+s.pal;
                        x++;col++;
                    }
                    for(;x<last;x+=2,col+=2){
                        unsigned pens=src[col>>1];
                        if(pens&15)line[x]=(pens&15)+s.pal;
                        if(pens>>4)line[x+1]=(pens>>4)+s.pal;
                    }
                    if(x==last){
                        unsigned pen=src[col>>1]&15;
                        if(pen)line[x]=pen+s.pal;
                    }
                    continue;
                }
                if(!wide && !retained){
                    /* The mirrored case consumes the same bytes right
                     * to left, with the high nibble first. */
                    int x=first;
                    if(!(col&1)){
                        unsigned pen=src[col>>1]&15;
                        if(pen)line[x]=pen+s.pal;
                        ++x;--col;
                    }
                    for(;x<last;x+=2,col-=2){
                        unsigned pens=src[col>>1];
                        if(pens>>4)line[x]=(pens>>4)+s.pal;
                        if(pens&15)line[x+1]=(pens&15)+s.pal;
                    }
                    if(x==last){
                        unsigned pen=src[col>>1]>>4;
                        if(pen)line[x]=pen+s.pal;
                    }
                    continue;
                }
                for(int x=first;x<=last;x++,col+=step){
                    unsigned pen=wide?src[col]:(src[col>>1]>>((col&1)*4))&15;
                    if(!pen)continue;
                    line[x]=pen+s.pal;
                    if(retained)direct[x>>5]&=~(1u<<(x&31));
                }
                continue;
            }
        }
        for(int x=first;x<=last;x++){
            unsigned pen=r64_sample(&s,x-s.x,dy);
            if(pen){line[x]=pen+s.pal;if(retained)direct[x>>5]&=~(1u<<(x&31));}
        }
    }
    if(v->job==2){
        for(unsigned x=start;x<=end;x++)dest[x]=(direct[x>>5]>>(x&31))&1?(uint16_t)~line[x]:line[x];
        return;
    }
    /* The full pen is the tag. Gradient entries additionally depend
     * on the scanline. A buffer alias keeps the per-row fallback. */
    if(!colours->shared)memset(colours->slot,0,sizeof colours->slot);
    unsigned prev=65536;uint16_t ink=0;
    for(unsigned x=start;x<=end;x++){
        if((direct[x>>5]>>(x&31))&1)dest[x]=line[x];
        else{
            if(line[x]!=prev){
                prev=line[x];
                uint32_t *slot=colours->slot+(prev&63u),tag=(prev+1u)<<16;
                if(prev>=512u)tag=0;
                else if(y<64 && prev>=colours->low && prev<colours->high)
                    tag=(0x8000u | (y<<8) | prev)<<16;
                if(!tag || (*slot&0xffff0000u)!=tag)*slot=tag|r64_colour(v,prev,y);
                ink=(uint16_t)*slot;
            }
            dest[x]=ink;
        }
    }
}
