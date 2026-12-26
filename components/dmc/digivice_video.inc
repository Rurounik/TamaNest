// SPDX-License-Identifier: GPL-3.0-or-later
// Cached display state is private to one loaded cartridge. Do not put
// display caches in Registers (the persistent R27/R28 state).
struct Object {
    U address;
    int16_t x,y;
    H attr;
    H dw,dh;       // extent on the display, including the transform
    B w,h,opacity; // source texture size and blend, independent of zoom
    B zoom,angle;
    int16_t pivot_x=0,pivot_y=0; // twice the centre of a rotated atlas
    int8_t grid_x=0,grid_y=0;
    H pitch=0;
    bool transformed() const {return zoom!=32 || angle;}
    bool operator==(const Object &) const = default;
};
struct Canvas {
    // Only the owner of the cartridge renders a native picture. Keep
    // these temporary arrays off the UI and worker stacks, including the
    // restore -> render -> cache miss -> filesystem call chain.
    struct Layout {
        B slots[4][128],shared[128];
        H offset[128];
        int8_t dx[128],dy[128];
    } plan;
    Object lists[2][128];
    B column[DV_SIDE];
    H raw[512],rgb[512];
    H scratch[64*64]; // one source tile if the optional texture cache is absent
};
Canvas *canvas=nullptr;
unsigned active_list=0;
bool repaint=true;
U texture_version=0;
U mask_base=0;
bool square=false,has_picture=false;
static constexpr H clear_pixel=DV_CLEAR; // impossible with green bit 9 replicated in bit 5

// Two choices of four-way set per size class, as in R36.
// A 16x16 icon must not evict a complete scrolling background. All of this
// storage is optional and can be discarded without affecting the cartridge.
struct TileKey { U address,age;H attr; B top,end; };
struct Row { B left,right,kind; };
enum : B { mixed_row,solid_row,flat_row };
// Ignore compositing attributes when looking up source texels. A sprite
// can cross layers or switch to blending without a new cartridge decode.
static constexpr H tex_mask=0x8fff;
static bool affected(H attr,unsigned banks) {
    if(!banks)return false;
    if((attr&3)==3)return true;
    // 6-bit indices read four consecutive groups of 16, wrapping at 256.
    unsigned group=(attr>>8)&15;
    return ((banks|(banks<<16))>>group)&((attr&3)==2?15u:1u);
}
struct Tile {
    TileKey keys[256];
    Row rows[256][64];
    H small[128][256],medium[80][1024],large[48][4096];
    H *data(unsigned i) {
        if(i<128)return small[i];
        if(i<208)return medium[i-128];
        return large[i-208];
    }
};
Tile *tiles=nullptr;
U tile_clock=0,tile_hits=0,tile_misses=0;
static_assert(sizeof(Tile)<670*1024);

struct Damage : DvBounds {
    void add(const Object &p) {
        int l=std::max(0,int(p.x)),r=std::min(int(DV_SIDE),p.x+p.dw);
        for(int y=std::max(0,int(p.y));y<std::min(int(DV_SIDE),p.y+p.dh);++y) {
            left[y]=std::min(left[y],B(l));right[y]=std::max(right[y],B(r));
        }
    }
};
Damage bounds{};
// The round bezel is a layer drawn by the cartridge. Suppress only its
// verified quads at the expected coordinates. Leave fades which make the
// centre opaque, other HUD layers and custom flash overlays untouched.
bool bezel(U address,H attr,int x,int y) const {
    if(!square || (attr&0xf0ff)!=0x20f1 || address-mask_base>=8192 ||
       (x!=0 && x!=64) || (y!=0 && y!=64) ||
       address!=mask_base+U(x*32+y*64) || canvas->rgb[(attr>>4)&240]!=clear_pixel)
        return false;
    for(U i=0;i<state->sectors;i++) {
        U sector=state->index[i];
        if(sector>=mask_base/BLOCK && sector<=(mask_base+8191)/BLOCK)return false;
    }
    return true;
}
// The high six bits are attributes, not part of the signed coordinates.
// Centres are already positioned by the guest's display-list builder.
// Work in units of 1/32 and use a quarter wave in Q14. No floating point
// or enlarged texture allocations in the scanline loop.
static int units(B zoom) {
    return zoom<=32 ? int(zoom) : 32+8*(zoom-32);
}
static int sine(unsigned phase) {
    static constexpr int16_t quarter[]={0,1606,3196,4756,6270,7723,9102,10394,
        11585,12665,13623,14449,15137,15679,16069,16305,16384};
    int value=quarter[(phase&16)?16-(phase&15):phase&15];
    return (phase&32)?-value:value;
}
Object object(unsigned slot) const {
    const H *s=state->regs+(0x7400-IO)+slot*4;
    // The guest clears the four primary words after the last active
    // object. Its extension table can still contain the previous scene.
    // A stale bank byte alone must not draw an 8x8 tile at (60,123).
    if(!(s[0]|s[1]|s[2]|s[3]))return {};
    const U ext=reg(0x7600+slot);
    const U index=((ext&255)<<16)|s[0];
    if(!index)return {};
    const H attr=s[3];
    // The extended object DMA also carries the six-bit blend level.
    // Zero contributes nothing. Bit 14 clear bypasses blending entirely.
    const B opacity=(attr&0x4000)?B((ext>>8)&63):64;
    if(!opacity)return {};
    int w=8<<((attr>>4)&3),h=8<<((attr>>6)&3);
    const B zoom=s[2]>>10,angle=s[1]>>10;
    if(!zoom)return {};
    int dw=w,dh=h;
    if(angle) {
        int c=std::abs(sine(angle+16)),t=std::abs(sine(angle));
        dw=((w*c+h*t)*units(zoom)+524287)>>19;
        dh=((w*t+h*c)*units(zoom)+524287)>>19;
    } else if(zoom!=32) {
        dw=std::max(1,(w*units(zoom)+16)>>5);
        dh=std::max(1,(h*units(zoom)+16)>>5);
    }
    int x=64+int((s[1]+512)&1023)-512-dw/2;
    int y=127-int((s[2]+512)&1023)+512-dh/2;
    // Keep offscreen members until their shared transform is known.
    if(!angle && zoom==32 && (x>=128 || x+dw<=0 || y>=128 || y+dh<=0))return {};
    U address=index*16-BOOT*2;
    if(square && !angle && zoom==32 && bezel(address,attr,x,y))return {};
    return {address,int16_t(x),int16_t(y),attr,H(dw),H(dh),B(w),B(h),opacity,zoom,angle};
}
// Zoomed effects use adjacent cells with a pitch slightly smaller than
// the nominal texture size. Derive shared edges from the actual centres.
// A rotated grid needs a common inverse transform too: independently
// rounded pivots otherwise leave holes or apply the same alpha twice.
static unsigned join_cells(Object *p,unsigned remaining) {
    const Object &a=*p;
    if(remaining<2 || !a.transformed() || a.h!=64 || (a.w!=64 && a.w!=32))return 1;
    const int c=sine(a.angle+16),s=sine(a.angle);
    const int w=units(a.zoom)*a.w/32,h=units(a.zoom)*2;
    const U stride=a.w*a.h*((a.attr&3)+1)/4;
    auto same=[&](const Object &b) {
        return a.attr==b.attr && a.zoom==b.zoom && a.angle==b.angle &&
               a.opacity==b.opacity && a.w==b.w && a.h==b.h;
    };
    // The 25th can emit the lower row of a mirrored effect first.
    // Determine order once per axis. A change of direction ends the grid.
    bool reverse_x=!a.angle && p[1].x<a.x,reverse_y=false;
    auto axis=[&](const Object &from,const Object &to,bool vertical) {
        int dx=to.x-from.x,dy=to.y-from.y;
        int u=dx*c+dy*s,v=dy*c-dx*s;
        if(vertical)std::swap(u,v);
        if(vertical?reverse_y:reverse_x)u=-u;
        const int size=vertical?h:w;
        // Allow one pixel of centre rounding on each axis. A row with
        // different orientation, spacing or attributes starts a new object.
        if(std::abs(v)>(a.angle?24576:0))return false;
        int distance=(u+8192)>>14;
        return distance>0 && distance<=size && size-distance<=1+size/12;
    };
    unsigned cols=1,rows=1;
    while(cols<remaining && cols<4 && same(p[cols]) && axis(p[cols-1],p[cols],false))++cols;
    reverse_y=!a.angle && cols<remaining && p[cols].y<a.y;
    for(;rows<4 && (rows+1)*cols<=remaining;rows++) {
        unsigned x=0;
        for(;x<cols;x++) {
            Object &b=p[rows*cols+x];
            if(!same(b) || !axis(p[(rows-1)*cols+x],b,true) || (x && !axis(p[rows*cols+x-1],b,false)))break;
        }
        if(x!=cols)break;
    }
    const unsigned count=rows*cols;
    if(count<2)return 1;
    unsigned adjacent=0;
    for(unsigned i=1;i<count;i++)
        if(p[i-1].address+stride==p[i].address || p[i].address+stride==p[i-1].address)++adjacent;
    // Empty corner tiles can alias the same blank texture. Do not infer
    // a grid from an arbitrary set of particles or repeated icons.
    if(!adjacent)return 1;
    if(a.angle) {
        if(a.w!=64 || rows<2 || cols<2)return 1;
        const Object &last=p[count-1];
        int dx=last.x-a.x,dy=last.y-a.y;
        int n=int(rows+cols-2);
        int pitch=((dx*c+dy*s)+(dy*c-dx*s)+8192*n)/(16384*n);
        if(pitch<1 || pitch>h)return 1;
        const int x2=a.x+last.x+2*(a.dw/2),y2=a.y+last.y+2*(a.dh/2);
        for(unsigned i=0;i<count;i++) {
            Object &b=p[i];
            b.pivot_x=x2;b.pivot_y=y2;b.pitch=pitch;
            b.grid_x=int(cols)-2*int(i%cols);
            b.grid_y=int(rows)-2*int(i/cols);
            // Include the fractional outer edge. Texture bounds below
            // enforce the exact half-open seam in shared coordinates.
            b.x-=2;b.y-=2;b.dw+=4;b.dh+=4;
        }
    } else {
        int left[5],top[5];
        auto edges=[&](int *edge,unsigned size,unsigned step,bool vertical) {
            auto centre=[&](unsigned i) {
                if(vertical?reverse_y:reverse_x)i=size-1-i;
                const Object &b=p[i*step];
                return vertical?b.y+b.dh/2:b.x+b.dw/2;
            };
            if(size==1) {
                edge[0]=vertical?a.y:a.x;
                edge[1]=edge[0]+(vertical?a.dh:a.dw);
                return;
            }
            for(unsigned i=1;i<size;i++)edge[i]=centre(i)-(centre(i)-centre(i-1))/2;
            edge[0]=edge[1]-(centre(1)-centre(0));
            edge[size]=edge[size-1]+centre(size-1)-centre(size-2);
        };
        edges(left,cols,1,false);edges(top,rows,cols,true);
        for(unsigned i=0;i<count;i++) {
            Object &b=p[i];
            unsigned x=i%cols,y=i/cols;
            if(reverse_x)x=cols-1-x;
            if(reverse_y)y=rows-1-y;
            b.x=left[x];b.y=top[y];
            b.dw=left[x+1]-left[x];b.dh=top[y+1]-top[y];
        }
    }
    return count;
}

// Both inputs are expanded RGB555 palette entries. Red and blue have
// enough separation for two simultaneous 6-bit weighted sums. Restore
// the replicated green bit so transparency remains unambiguous.
static inline H blend_pixel(H bg,H fg,U opacity) {
    U inv=64-opacity;
    U rb=(U(fg&0xf81f)*opacity+U(bg&0xf81f)*inv+0x10020u)>>6;
    U green=(U(fg&0x07c0)*opacity+U(bg&0x07c0)*inv+0x800u)>>6;
    return H((rb&0xf81f)|(green&0x07c0)|((green>>5)&0x20));
}
// Rasterize once, in native coordinates. A moving object needs its whole
// texture (a clipped edge may still be visible in an intermediate frame).
// Ordinary frames do not pay for a depth buffer.
template<bool moving,bool depth>
void paint(const Object &p,const Damage &clip,H *target,B *owner,B order) {
    const int bpp=2*((p.attr&3)+1),stride=p.w*bpp/8;
    const U bank=(p.attr>>4)&240;
    const H *lut=canvas->rgb+((p.attr&0x8000)?256:0);
    // A span cannot cross a flash sector without rechecking its overlay.
    U cached=~0u;
    const B *base=nullptr;
    int bottom=moving?p.y+p.h:std::min(int(DV_SIDE),p.y+p.h);
    for(int y=moving?p.y:std::max(0,int(p.y));y<bottom;y++) {
        int l=moving?p.x:std::max(int(p.x),int(clip.left[y]));
        int r=moving?p.x+p.w:std::min(p.x+p.w,int(clip.right[y]));
        if(l>=r) continue;
        int line=(p.attr&8)?p.h-1-(y-p.y):y-p.y;
        U addr=p.address+line*stride;
        U sect=addr&~(BLOCK-1),offset=addr%BLOCK;
        if(cached!=sect) {cached=sect;base=rom(sect);}
        const B *src=base+offset;
        B row[64];
        if(offset+stride>BLOCK) {
            unsigned n=BLOCK-offset;
            memcpy(row,src,n);memcpy(row+n,rom(addr+n),stride-n);
            src=row;
        }
        H *out=moving?target+(y-p.y)*p.w:target+y*DV_SIDE+l;
        const bool flipped=p.attr&4;
        int x=flipped?p.w-1-(l-p.x):l-p.x,step=flipped?-1:1;
        if constexpr(moving) {
            // Most background tiles are packed four indices per three
            // bytes. Read each byte once without crossing the row end.
            if(bpp==4 && !flipped) {
                for(int i=0;i<p.w;i+=2) {
                    unsigned packed=*src++;
                    out[i]=lut[bank+(packed>>4)];
                    out[i+1]=lut[bank+(packed&15)];
                }
                continue;
            }
            if(bpp==6 && !flipped && bank<=192) {
                for(int i=0;i<p.w;i+=4,src+=3) {
                    unsigned a=src[0],b=src[1],c=src[2];
                    out[i]=lut[bank+(a>>2)];
                    out[i+1]=lut[bank+(((a&3)<<4)|(b>>4))];
                    out[i+2]=lut[bank+(((b&15)<<2)|(c>>6))];
                    out[i+3]=lut[bank+(c&63)];
                }
                continue;
            }
        }
        for(int i=l;i<r;++i,x+=step) {
            unsigned v;
            if(bpp==4) v=(src[x>>1]>>((1-(x&1))*4))&15;
            else if(bpp==8) v=src[x];
            else if(bpp==2) v=(src[x>>2]>>((3-(x&3))*2))&3;
            else {
                int bit=x*6,pos=bit/8,shift=bit&7;
                v=unsigned(src[pos])<<8;
                if(shift>2)v|=src[pos+1];
                v=(v>>(10-shift))&63;
            }
            H colour=lut[(bank+v)&255];
            if(moving || colour!=clear_pixel) {
                if constexpr(!moving) {
                    if(p.opacity<64)colour=blend_pixel(out[i-l],colour,p.opacity);
                }
                out[i-l]=colour;
                if constexpr(depth)owner[y*DV_SIDE+i]=order;
            }
        }
    }
}
static unsigned tile_set(unsigned area,U h) {
    return area<=256?4*(h%32):area<=1024?128+4*(h%20):208+4*(h%12);
}
unsigned acquire(const Object &p,const Damage &clip) {
    const unsigned area=p.w*p.h;
    H attr=p.attr&tex_mask;
    U hash=((p.address>>4)^(attr*0x9e3779b9u))*0x85ebca6bu;
    hash^=hash>>16;
    // Check the primary set first. A second independent choice on a miss
    // reduces evictions when menu labels and icons use the same set.
    const unsigned first=tile_set(area,hash);
    unsigned slot=first;
    for(unsigned pass=0;pass<2;pass++) {
        unsigned base=pass?tile_set(area,hash>>16):first;
        if(pass && base==first)break;
        for(unsigned i=base;i<base+4;i++) {
            TileKey &key=tiles->keys[i];
            if(key.age && key.address==p.address && key.attr==attr) {
                ++tile_hits;key.age=++tile_clock;return i;
            }
            if(key.age<tiles->keys[slot].age)slot=i;
        }
    }
    ++tile_misses;
    H *data=tiles->data(slot);
    paint<true,false>(p,clip,data,nullptr,0);
    B top=p.h,end=0;
    for(int j=0;j<p.h;j++) {
        const H *row=data+j*p.w;
        int l=0,r=p.w;
        while(l<r && row[l]==clear_pixel)++l;
        while(r>l && row[r-1]==clear_pixel)--r;
        if(l<r) {
            if(!end)top=B(j);
            end=B(j+1);
        }
        int i=l;
        while(i<r && row[i]!=clear_pixel)++i;
        B kind=i==r?solid_row:mixed_row;
        if(kind==solid_row && r-l>=8 && !memcmp(row+l,row+l+1,(r-l-1)*sizeof(H)))kind=flat_row;
        tiles->rows[slot][j]={B(l),B(r),kind};
    }
    tiles->keys[slot]={p.address,++tile_clock,attr,top,end};
    return slot;
}

// Sample at pixel centres, using the same flipped/palettised source for
// every scale. The cartridge may place a centre outside the screen while
// a corner still contributes. Only paint the damaged spans.
void paint_transform(const Object &p,const Damage &clip,int top,int end,B *owner,B order) {
    const H *data;
    const Row *spans=nullptr;
    int v_start=0,v_end=p.h<<14;
    if(tiles) {
        unsigned slot=acquire(p,clip);
        const TileKey &key=tiles->keys[slot];
        if(!key.end)return;
        v_start=key.top<<14;
        v_end=key.end<<14;
        data=tiles->data(slot);
        spans=tiles->rows[slot];
    } else {
        paint<true,false>(p,clip,canvas->scratch,nullptr,0);
        data=canvas->scratch;
    }
    const int width=p.dw,height=p.dh;
    int c=0,t=0;
    if(p.angle) {
        const int scale=p.pitch?p.pitch:2*units(p.zoom);
        c=sine(p.angle+16)*32/scale;t=sine(p.angle)*32/scale;
    } else {
        // Use the same rounding on partial and full redraws. One lookup
        // per visible column, independent of the number of output rows.
        for(int x=std::max(0,int(p.x));x<std::min(p.x+width,int(DV_SIDE));x++)
            canvas->column[x]=(2*(x-p.x)+1)*p.w/(2*width);
    }
    for(int y=top;y<end;++y) {
        int l=std::max(int(p.x),int(clip.left[y]));
        int r=std::min(p.x+width,int(clip.right[y]));
        if(l>=r)continue;
        H *dst=pixels+y*DV_SIDE;
        if(!p.angle) {
            int line=(2*(y-p.y)+1)*p.h/(2*height);
            const H *row=data+line*p.w;
            if(spans) {
                Row span=spans[line];
                if(span.left>=span.right)continue;
                if(span.kind==flat_row && !span.left && span.right==p.w) {
                    H fg=*row;
                    if(p.opacity==64)std::fill(dst+l,dst+r,fg);
                    else for(int x=l;x<r;x++)dst[x]=blend_pixel(dst[x],fg,p.opacity);
                    if(owner)memset(owner+y*DV_SIDE+l,order,r-l);
                    continue;
                }
            }
            for(int x=l;x<r;++x) {
                H colour=row[canvas->column[x]];
                if(colour==clear_pixel)continue;
                dst[x]=p.opacity<64?blend_pixel(dst[x],colour,p.opacity):colour;
                if(owner)owner[y*DV_SIDE+x]=order;
            }
            continue;
        }
        int dx=2*l+1-(p.pitch?p.pivot_x:2*p.x+width);
        int dy=2*y+1-(p.pitch?p.pivot_y:2*p.y+height);
        int u=(p.w<<13)*(p.pitch?p.grid_x:1)+c*dx+t*dy;
        int v=(p.h<<13)*(p.pitch?p.grid_y:1)+c*dy-t*dx;
        for(int x=l;x<r;++x,u+=2*c,v-=2*t) {
            if(U(u)>=(U(p.w)<<14) || U(v-v_start)>=U(v_end-v_start))continue;
            H colour=data[(v>>14)*p.w+(u>>14)];
            if(colour==clear_pixel)continue;
            dst[x]=p.opacity<64?blend_pixel(dst[x],colour,p.opacity):colour;
            if(owner)owner[y*DV_SIDE+x]=order;
        }
    }
}

void paint_native(const Object &p,const Damage &clip,B *owner=nullptr,B order=0) {
    int end=std::min(128,p.y+p.dh);
    int y=std::max(0,int(p.y));
    while(y<end && (clip.left[y]>=p.x+p.dw || clip.right[y]<=p.x ||
                    clip.left[y]>=clip.right[y]))++y;
    if(y>=end)return;
    if(p.transformed()) {
        paint_transform(p,clip,y,end,owner,order);
        return;
    }
    if(!tiles) {
        if(owner)paint<false,true>(p,clip,pixels,owner,order);
        else paint<false,false>(p,clip,pixels,nullptr,0);
        return;
    }
    unsigned slot=acquire(p,clip);
    const TileKey &key=tiles->keys[slot];
    y=std::max(y,p.y+key.top);
    end=std::min(end,p.y+key.end);
    const H *data=tiles->data(slot);
    for(;y<end;y++) {
        int line=y-p.y;
        Row span=tiles->rows[slot][line];
        int l=std::max(p.x+span.left,int(clip.left[y]));
        int r=std::min(p.x+span.right,int(clip.right[y]));
        if(l>=r)continue;
        const H *src=data+line*p.w+(l-p.x);
        H *dst=pixels+y*128+l;
        if(p.opacity<64 && span.kind==flat_row) {
            // Flat washes are frequent during evolution. Their source
            // channels are constant across this span, even at clip edges.
            H fg=*src;
            for(int i=0;i<r-l;++i)dst[i]=blend_pixel(dst[i],fg,p.opacity);
            if(owner)memset(owner+y*128+l,order,r-l);
        } else if(p.opacity<64) {
            for(int i=0;i<r-l;i++)if(src[i]!=clear_pixel) {
                dst[i]=blend_pixel(dst[i],src[i],p.opacity);
                if(owner)owner[y*128+l+i]=order;
            }
        } else if(span.kind!=mixed_row) {
            memcpy(dst,src,(r-l)*sizeof(H));
            if(owner)memset(owner+y*128+l,order,r-l);
        } else for(int i=0;i<r-l;i++)if(src[i]!=clear_pixel) {
            dst[i]=src[i];
            if(owner)owner[y*128+l+i]=order;
        }
    }
}

void texture(const Object &p,const Damage &clip,DvTween *out,unsigned start) {
    if(tiles)memcpy(out->texels+start,tiles->data(acquire(p,clip)),p.w*p.h*sizeof(H));
    else paint<true,false>(p,clip,out->texels+start,nullptr,0);
    for(int y=0;y<p.h;y++) {
        const H *line=out->texels+start+y*p.w;
        int l=0,r=p.w;
        while(l<r && line[l]==clear_pixel)++l;
        while(r>l && line[r-1]==clear_pixel)--r;
        // A solid scanline needs only its moving edges refreshed.
        bool flat=l==0 && r==p.w && !memcmp(line,line+1,(r-1)*sizeof(H));
        out->spans[start/8+y]={B(l),B(r),B(flat)};
    }
}

static void swept(Damage &clip,const Object &p,int dx,int dy) {
    int l=std::max(0,p.x-std::max(dx,0)),r=std::min(128,p.x+p.w-std::min(dx,0));
    int t=std::max(0,p.y-std::max(dy,0)),b=std::min(128,p.y+p.h-std::min(dy,0));
    for(int y=t;y<b;y++) {
        clip.left[y]=std::min(clip.left[y],B(l));
        clip.right[y]=std::max(clip.right[y],B(r));
    }
}

static bool joined(const DvTween &m,const DvPart &a,const DvPart &b,int v,int x) {
    if(b.dx!=a.dx || b.dy || a.y!=b.y || v>=b.h || !m.spans[b.start/8+v].flat ||
       (x==a.x ? b.x+b.w!=x : b.x!=x))return false;
    return m.texels[a.start+v*a.w]==m.texels[b.start+v*b.w];
}
static void edge(DvTween &m,unsigned j,int v,int x) {
    const DvPart &a=m.parts[j];
    int l=std::max(0,x-std::max(0,int(a.dx)));
    int r=std::min(128,x-std::min(0,int(a.dx)));
    if(l>=r)return;
    // Adjacent layers with consecutive draw order act as one surface.
    if((j && m.parts[j-1].order+1==a.order &&
             joined(m,a,m.parts[j-1],v,x)) ||
       (j+1<m.count && m.parts[j+1].order==a.order+1 &&
             joined(m,a,m.parts[j+1],v,x)))return;
    m.rows[(a.y+v)/2]|=(~0u<<(l/4))&(~0u>>((128-r)/4));
}

void finish_motion(DvTween &m) {
    // Preserve the layers below moving objects and reconstruct the exact
    // native end position for saves, thumbnails and the normal renderer.
    memcpy(m.base,pixels,sizeof m.base);
    for(unsigned j=0;j<m.count;j++) {
        const DvPart &a=m.parts[j];
        // The worker needs a conservative native clip. The panel only
        // needs the span swept by non-transparent pixels of each row.
        for(int v=0;v<a.h;v++) {
            auto span=m.spans[a.start/8+v];
            if(span.left==span.right)continue;
            if(span.flat && !a.dy) {
                if(unsigned(a.y+v)<DV_SIDE) {
                    edge(m,j,v,a.x);
                    edge(m,j,v,a.x+a.w);
                }
                continue;
            }
            int l=std::max(0,a.x+span.left-std::max(0,int(a.dx)));
            int r=std::min(128,a.x+span.right-std::min(0,int(a.dx)));
            if(l>=r)continue;
            U mask=(~0u<<(l/4))&(~0u>>((128-r)/4));
            int top=std::max(0,a.y+v-std::max(0,int(a.dy)));
            int bottom=std::min(127,a.y+v-std::min(0,int(a.dy)));
            if(top>bottom)continue;
            for(int row=top/2;row<=bottom/2;row++)m.rows[row]|=mask;
        }
        for(int y=std::max(0,int(a.y));y<std::min(128,a.y+a.h);y++) {
            const H *line=m.texels+a.start+(y-a.y)*a.w;
            auto span=m.spans[a.start/8+(y-a.y)];
            for(int x=std::max(0,a.x+span.left);x<std::min(128,a.x+span.right);x++) {
                H c=line[x-a.x];
                if(c!=clear_pixel && m.depth[y*128+x]<a.order)pixels[y*128+x]=c;
            }
        }
    }
    for(U mask:m.rows)if(mask)return;
    m.count=0;
}

// Some cartridges compact the object list when a particle leaves the
// viewport. Reserve exact matches first. Then accept only an unambiguous
// nearby copy of the same graphic with the same bank, layer and flip.
void motion_vectors(int8_t *dx,int8_t *dy,unsigned &appeared) const {
    const Object *before=canvas->lists[active_list^1],*now=canvas->lists[active_list];
    bool used[128]={};
    for(int i=0;i<128;i++)used[i]=now[i].w && now[i]==before[i];
    // Slot compaction can put an identical glyph in the previous slot of
    // its neighbour. Reserve stationary copies before assigning any motion.
    for(int i=0;i<128;i++) {
        const Object &p=now[i];
        if(!p.w || p.transformed() || p==before[i])continue;
        for(int j=std::max(0,i-8);j<=std::min(127,i+8);j++) {
            if(!used[j] && before[j]==p) {used[j]=true;dx[i]=127;break;}
        }
    }
    for(int i=0;i<128;i++) {
        if(dx[i]==127) {dx[i]=0;continue;}
        const Object &p=now[i];
        if(!p.w || p.transformed() || p==before[i])continue;
        int match=-1;
        const Object &old=before[i];
        if(!used[i] && old.w && !old.transformed() && old.address==p.address && old.attr==p.attr &&
           std::abs(p.x-old.x)<=24 && std::abs(p.y-old.y)<=24) {
            match=i;
        }
        const int distance=std::abs(p.x-old.x)+std::abs(p.y-old.y);
        if(match<0 || (distance>1 && p.w<=32)) {
            int best=match<0?13:std::min(13,distance+1);
            for(int j=std::max(0,i-8);j<=std::min(127,i+8);j++) {
                const Object &q=before[j];
                if(used[j] || !q.w || q.transformed() || q.address!=p.address || q.attr!=p.attr)continue;
                int dist=std::abs(p.x-q.x)+std::abs(p.y-q.y);
                if(dist<best) {match=j;best=dist;}
                else if(dist==best && match!=i)match=-1;
            }
        }
        // The 25th alternates adjacent 64x64 4-bpp walking cels.
        // Keep the new pose and interpolate only its short translation.
        if(match<0 && model==DV_25 && !used[i] && !old.transformed() && old.w==64 && p.w==64 &&
           p.h==64 && old.attr==p.attr && (p.attr&3)==1 &&
           (old.address+2048==p.address || p.address+2048==old.address) &&
           std::abs(p.x-old.x)+std::abs(p.y-old.y)<=6)match=i;
        if(match<0) {++appeared;continue;}
        used[match]=true;
        dx[i]=p.x-before[match].x;
        dy[i]=p.y-before[match].y;
    }
}

void render(DvTween *out=nullptr) {
    Damage &clip=bounds;
    memset(clip.left,repaint?0:DV_SIDE,sizeof clip.left);
    memset(clip.right,repaint?DV_SIDE:0,sizeof clip.right);
    unsigned changed[2]={};
    for(unsigned i=0;i<512;i++) {
        H c=i<256?reg(0x7300+i):state->palette2[i-256];
        if(!repaint && canvas->raw[i]==c)continue;
        canvas->raw[i]=c;
        canvas->rgb[i]=(c&0x8000)?clear_pixel:((c&0x7fe0)<<1)|((c>>4)&0x20)|(c&31);
        changed[i>>8]|=1u<<((i>>4)&15);
    }
    if(repaint || changed[0] || changed[1]) {
        ++texture_version;
        // A 6/8-bit texture can reference more than one bank.
        if(tiles)for(auto &key:tiles->keys) {
            U banks=changed[key.attr>>15];
            if(repaint || affected(key.attr,banks))
                key.age=0;
        }
    }
    auto &[slots,shared,offset,dx,dy]=canvas->plan;
    B count[4]={};
    if(out && !repaint) {
        memset(dx,0,sizeof dx);
        memset(dy,0,sizeof dy);
    }
    unsigned moving=0,texels=0,appeared=0,visible=0;
    if(out)out->count=0;
    if(repaint)out=nullptr;
    const Object *previous=canvas->lists[active_list];
    active_list^=1;
    Object *objects=canvas->lists[active_list];
    bool transformed=false;
    unsigned planes=0,effects=0,moving_cells=0;
    for(unsigned i=0;i<128;++i) {
        objects[i]=object(i);
        transformed|=objects[i].w && objects[i].transformed();
    }
    if(transformed)for(unsigned i=0;i<128;) {
        const unsigned end=i+join_cells(objects+i,128-i);
        for(;i<end;i++) {
            Object &p=objects[i];
            if(p.w && (p.x>=128 || p.x+p.dw<=0 || p.y>=128 || p.y+p.dh<=0))p={};
        }
    }
    for(unsigned i=0;i<128;i++) {
        const Object &old=previous[i],&p=objects[i];
        if(p.w) {
            slots[(p.attr>>12)&3][count[(p.attr>>12)&3]++]=B(i);
            if(out && p.w==64 && p.h==64) {
                if(p.transformed())++effects;
                else if(p.opacity==64 && (p.y==0 || p.y==64))++planes;
            }
        }
        if(!repaint) {
            if(old==p) {
                unsigned banks=changed[p.attr>>15];
                if(!p.w || !affected(p.attr,banks))continue;
            } else {
                clip.add(old);
            }
            clip.add(p);
        }
    }
    // On a walk the D-Ark wraps three independently scrolling planes,
    // dropping and inserting columns at the edges. A departing column
    // cannot be recovered from the next display list. Present the complete
    // guest picture throughout a panorama, including its wrap frames.
    // Multi-cell zooms and rotations likewise have only one valid pose.
    if(effects>=4)out=nullptr;
    if(out) {
        motion_vectors(dx,dy,appeared);
        // A depth-only tween cannot move an object underneath translucent
        // foreground. Composite through the last such layer at native
        // cadence. Opaque parts above it can still move independently.
        bool flatten=false;
        for(int layer=3;layer>=0;--layer)for(int k=count[layer];k>0;--k) {
            B i=slots[layer][k-1];
            if(objects[i].opacity<64)flatten=true;
            if(flatten)dx[i]=dy[i]=0;
        }
        for(B n:count)visible+=n;
        for(unsigned i=0;i<128;i++)if(dx[i] || dy[i]) {
            const Object &p=objects[i];
            ++moving;shared[i]=B(i);
            if(p.w==64 && p.h==64)++moving_cells;
            // A panorama can use the same texture on both edges.
            for(unsigned j=0;j<i;j++) {
                const Object &q=objects[j];
                if((dx[j] || dy[j]) && q.address==p.address && q.attr==p.attr) {
                    shared[i]=B(j);break;
                }
            }
            if(shared[i]==i)texels+=p.w*p.h;
        }
    }
    if((planes>=12 && moving_cells>=3) || !moving || moving>DV_PARTS || texels>DV_TEXELS || appeared*2>visible)out=nullptr;
    if(out) {
        memset(out->rows,0,sizeof out->rows);
        memset(out->depth,0,sizeof out->depth);
        for(unsigned i=0;i<128;i++)if(dx[i] || dy[i])
            swept(clip,objects[i],dx[i],dy[i]);
    }
    bool any=false;
    for(unsigned y=0;y<DV_SIDE;y++) if(clip.left[y]<clip.right[y]) {
        any=true;
        std::fill(pixels+y*DV_SIDE+clip.left[y],pixels+y*DV_SIDE+clip.right[y],H(0));
    }
    // Replay all intersecting layers, including the background under a
    // moved or removed sprite and anything covering the new position.
    unsigned start=0;
    B order=0;
    if(any) for(unsigned layer=0;layer<4;layer++) {
        for(unsigned k=0;k<count[layer];k++) {
            const unsigned i=slots[layer][k];
            const Object &p=objects[i];
            ++order;
            if(!out)paint_native(p,clip);
            else if(dx[i] || dy[i]) {
                if(shared[i]==i) {
                    offset[i]=H(start);
                    unsigned size=p.w*p.h;
                    // Stable ordering within each layer guarantees that
                    // the first instance precedes all aliases of this tile.
                    if(size==4096 && !(start&4095)) {
                        auto &key=out->tiles[start/4096];
                        if(key.attr!=p.attr || key.address!=p.address || key.version!=texture_version) {
                            texture(p,clip,out,start);
                            key={p.address,texture_version,p.attr};
                        }
                    } else {
                        out->tiles[start/4096].attr=0;
                        out->tiles[(start+size-1)/4096].attr=0;
                        texture(p,clip,out,start);
                    }
                    start+=size;
                }
                out->parts[out->count++]={p.x,p.y,dx[i],dy[i],p.w,p.h,order,offset[shared[i]]};
            } else paint_native(p,clip,out->depth,order);
        }
    }
    if(out && out->count) {
        finish_motion(*out);
        memcpy(out->end,pixels,sizeof out->end);
    }
    repaint=false;
    has_picture=true;
}
