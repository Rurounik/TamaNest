// SPDX-License-Identifier: GPL-3.0-or-later
// Native spans for the unSP display-list builder. Addresses are word PCs.
// Check the entire span at open, then validate each call's data and slice.
// All outputs, including scratch words, are guest state. No texture or
// palette values are assumed constant between calls.
struct DrawOps {
    U emit=0,copy=0,scale=0,mul=0,small=0,wide=0,place=0,norm=0;
    U copy12[2]={},point=0,offset=0,resize=0;
    U cell=0,group=0,effect=0,stage[2]={},spin=0;
    U cells=0,slots=0,find=0,scan=0,record=0,children=0;
    U text=0,center[3]={},transfer=0,fade=0,particles=0,rotate=0;
    // Keep the existing 256-byte filter. Match the complete word
    // PC when possible. Collisions still get the exact native_bp check.
    H bp_site[128]={};
    void add_bp(U pc) {
        if(pc-BOOT>=PINNED/2)return;
        H &tag=bp_site[pc&127];
        tag=tag && tag!=(pc>>7)?0xffff:H(pc>>7);
    }
    bool has_bp(U pc) const {
        H tag=bp_site[pc&127];
        return tag==(pc>>7) || tag==0xffff;
    }
    template<class Match>
    void setup(DvModel model,Match match) {
        struct Sites { U emit,copy,scale,scale_id,small,small_id,wide,wide_id; };
        static constexpr Sites sites[]={
            {},
            {0x2cbf9,0x3c218,0x1fca2,0x0cca15f2,0x38633,0xd179a73d,0x394d9,0xe8f168ad},
            {0x2849e,0x3975e,0x60854,0x4770128b,0x0fd6f,0x69ee7674,0x31b9b,0x37c2a8d0},
            {0x2df42,0x396e5,0x527db,0xf53f2c72,0x34ec9,0x2ecaa226,0x36cb0,0x2888003e}
        };
        static constexpr U transforms[][7]={
            {},{0x3a56a,0x3a93a,0x9089b3c7,0x3ab34,0x8019d3bd,0x3ac58,0x377cf988},
            {0x3544c,0x3581c,0xd6f69a6f,0x35a16,0x8f7a10a5,0x35b3a,0x6ea5ff64},
            {0x37b9b,0x37f6b,0x0a9b70e3,0x38165,0x6568e559,0x38289,0x532a52b0}
        };
        const U *m=transforms[model];
        for(U i=0;i<2;i++) {
            U pc=m[0]+55*i;
            if(match(pc,33,0x4152daaf))copy12[i]=pc;
        }
        if(match(m[1],250,m[2]))point=m[1];
        if(match(m[3],232,m[4]))offset=m[3];
        if(match(m[5],206,m[6]))resize=m[5];
        auto &p=sites[model];
        static constexpr U menu[][6]={
            {},{0x88416a81,0x6db62d04,0x186c4,0xbcd58b08,0xf2674190,0x44d6f},
            {0xe73ecee8,0xd1ef5c9d,0x14e27,0x824cc4d8,0x117b4340,0x49164},
            {0x0fb7903e,0x28ed44b2,0x18f7d,0xbcd58b08,0xf2674190,0}
        };
        static constexpr U copies[]={0,0x56523,0x5fa1d,0x51a85};
        if(match(copies[model],19,0x96f98195))transfer=copies[model];
        static constexpr U fades[][2]={
            {},{0x3c432,0x91e83407},{0x39978,0x55bbd563},{0x398ff,0x43b3fcc6}
        };
        const auto &f=fades[model];
        if(match(f[0],73,f[1]))fade=f[0];
        static constexpr U updates[]={0,0x1f18c,0x1d653,0x1f701};
        if(match(updates[model],92,0x50948a23))particles=updates[model];
        const auto &t=menu[model];
        if(match(p.emit-0x2ae,49,0x4eb0eb80))cell=p.emit-0x2ae;
        if(match(p.emit-0x1d0,169,t[0]))group=p.emit-0x1d0;
        if(match(p.emit-0xb9,160,t[1]))effect=p.emit-0xb9;
        for(U i=0;i<2;i++) {
            U at=t[2]+i*0x42;
            if(match(at,41,t[3+i]))stage[i]=at;
        }
        if(t[5] && match(t[5],8,0xfb8fb7c4))spin=t[5];
        if(match(p.emit,232,0xd5a842d9))emit=p.emit;
        const U xy_id[]={0,0x86b63a8f,0x6aca45d1,0x14ca9f79};
        if(match(p.emit-0x114,46,xy_id[model]))place=p.emit-0x114;
        static constexpr U lists[][4]={
            {},{0x8c7fa3e6,0x3c1a8,0x9036cc62,0x9618243e},
            {0x0842e6e4,0x396ee,0xf3b10112,0x28871f71},
            {0xe2d4a720,0x39675,0xd2260204,0xe7d24afe}
        };
        const U *list=lists[model];
        if(match(p.emit-0x127,544,list[0]))cells=p.emit-0x127;
        if(match(list[1],44,list[2]) && match(list[1]+0x47d,5,list[3]))slots=list[1];
        static constexpr U searches[][5]={
            {},{0x3c05b,0x4f859dd8,0x9538,0x57ab2,0x78b8beac},
            {0x395a1,0x1b0686d6,0x952b,0x61014,0xd146a480},
            {0x39538,0xa1d96d6c,0x953f,0x52f46,0x90477f52}
        };
        const auto &q=searches[model];
        if(match(q[0],model==DV_25?41:49,q[1]) && match(q[2],17,0x66ebd738))find=q[0];
        if(match(q[3],39,q[4]))scan=q[3]+9;
        static constexpr U nodes[][4]={
            {},{0x2c8c1,0x88b5a50c,0x17fbb,0xb970a5ab},
            {0x28166,0xe8ec2cdc,0x12334,0x9ee1e1d9},
            {0x2dc0a,0x355a6728,0x14aa0,0x1ca3dd88}
        };
        const auto &node=nodes[model];
        if(match(0x1ffed,18,0x4c7b4394)) {
            mul=0x1ffed;
            if(match(p.emit+0x25b,76,0x7cfde929))rotate=p.emit+0x25b;
            if(match(node[0],136,node[1]))record=node[0];
            if(match(node[2],168,node[3]))children=node[2];
        }
        static constexpr U labels[][4]={
            {},{0x361f3,0x8cd8d1d3,0x366ce,0x36525},
            {0x2f22b,0x867f0bf7,0x2f706,0x2f55d},
            {0x33a37,0x9c41e9fc,0x33f0c,0x33d63}
        };
        const auto &font=labels[model];
        if(match(font[0],model==DV_25?65:71,font[1]))text=font[0];
        if(match(font[2],81,0x56c549c6))center[0]=font[2];
        if(match(font[2]+0xad,83,0x2495f78b))center[1]=font[2]+0xad;
        if(match(font[3],83,0x3382c711))center[2]=font[3];
        const U shifts[]={0,0x57b7f,0x09feb,0x53029};
        if(match(shifts[model],20,0x30049bf1))norm=shifts[model];
        if(match(p.copy,26,0x59d8d5c9))copy=p.copy;
        if(match(p.scale,57,p.scale_id))scale=p.scale;
        if(match(p.small,508,p.small_id))small=p.small+0x170;
        if(match(p.wide,500,p.wide_id))wide=p.wide+0x169;
    }
    void select_bp(U order,U div64) {
        for(U pc:{text,center[0],center[1],center[2],record,children,find,scan,
                  cells,slots,emit,place,copy,copy12[0],copy12[1],stage[0],stage[1],
                  spin,order,div64,div64-0x17e,fade,particles,rotate})add_bp(pc);
    }
} draw;

// Restrict a burst to one immutable mapping. Never retain a pointer over
// another bus operation. The next iteration rechecks both bank and overlay.
const H *rom_run(U addr,U count) {
    if(addr<BOOT || addr>=0x400000 || (addr&(BLOCK/2-1))+count>BLOCK/2)return nullptr;
    if(addr>=0x200000 && (reg(0x7810)&7))
        addr=(addr&0x1fffff)|(U(reg(0x7810)&7)<<21);
    return reinterpret_cast<const H *>(rom((addr-BOOT)*2));
}

// Copy a palette run from cartridge into the guest's staging area. The
// normal loop still handles its terminating branch and all special effects.
unsigned palette_run(U *r,H *mem,U &sr,unsigned budget) {
    if(r[5]>=RAM-10)return 0;
    H *bp=mem+r[5];
    U src=bp[6]|(U(bp[7])<<16),dst=bp[8];
    U n=std::min<U>(bp[10],budget/24);
    n=std::min<U>(n,BLOCK/2-(src&(BLOCK/2-1)));
    if(!n || bp[9] || !dst || dst+n>r[5])return 0;
    auto ptr=rom_run(src,n);
    if(!ptr)return 0;
    memcpy(mem+dst,ptr,n*sizeof(H));
    src+=n;dst+=n;
    bp[6]=H(src);bp[7]=H(src>>16);bp[8]=H(dst);bp[10]-=n;
    r[1]=dst;r[2]=0;r[3]=H(src-1);r[4]=mem[dst-1];
    sr=(sr&63)|UNSP_Z;
    return 24*n;
}

// Rotate one sprite centre. This sequence calls the same signed product
// helper four times. Keep wrapping 32-bit arithmetic, the shift by 11,
// and the stack and flags left by the last call.
static bool rotate_center(U *r,H *mem,U &sr,U &sb,U ip) {
    const U sp=r[0],frame=r[5];
    if(sp<7 || sp>=frame || frame>=RAM-40)return false;
    H *bp=mem+frame;
    U x=U(int16_t(bp[21])),y=U(int16_t(bp[22]));
    U a=bp[12]|(U(bp[13])<<16),b=bp[10]|(U(bp[11])<<16);
    U ax=a*x,bx=b*x,ay=a*y;
    bp[37]=H(ax);bp[38]=ax>>16;bp[39]=H(bx);bp[40]=bx>>16;
    bp[23]=H((ax-b*y)>>11);
    bp[24]=H((bx+ay)>>11);
    mem[sp]=bp[13];mem[sp-1]=bp[12];
    mem[sp-2]=y>>16;mem[sp-3]=H(y);mem[sp-4]=H(ip+64);
    mem[sp-5]=nz((sr&0xfc00)|(ip>>16),bp[13]);mem[sp-6]=frame;
    sb=H(y)>>12;
    U high=(ay>>16)+(bx>>16)+((U(H(ay))+H(bx))>>16);
    sr=nz(nzsc(sr,ay>>16,bx>>16,high),bp[24]);
    r[1]=r[3]=bp[24];r[2]=11;r[4]=H(int16_t(high)>>11);
    return true;
}

// Brighten a span in the guest's RGB555 scratch palette. Bit 15 is
// transparency. Preserve the stack temporaries for the final colour.
// The loop exit and any partial iteration still run on the interpreter.
unsigned fade_run(U *r,H *mem,U &sr,U &sb,unsigned budget) {
    if(r[5]>=RAM-40)return 0;
    H *bp=mem+r[5];
    const U base=bp[8],factor=bp[32];
    const U n=std::min<U>(bp[10],budget/68);
    if(!n || !base || bp[9] || base+n>r[5] || factor>32)return 0;
    auto channel=[&](U v) {
        v&=31;
        return v+(((31-v)*factor)>>5);
    };
    for(U j=0;j<n;j++) {
        U c=mem[base+j];
        U red=channel(c>>10),green=channel(c>>5),blue=channel(c);
        mem[base+j]=(c&0x8000)|(red<<10)|(green<<5)|blue;
        if(j+1==n) {
            bp[37]=c;bp[38]=red;bp[39]=green;bp[40]=blue;
            r[1]=green<<5;r[2]=base+n;
            r[3]=0;r[4]=mem[base+j];
        }
    }
    bp[8]+=n;bp[10]-=n;
    sr=(sr&63)|UNSP_Z;sb=0;
    return 68*n;
}

// Four independent 32-bit additions in the particle update, using the
// cartridge's fixed-point values, including their unsigned wrap.
static bool move_particles(U *r,H *mem,U &sr) {
    U frame=r[5];
    if(frame>=RAM-1 || mem[frame+1] || !mem[frame] || U(mem[frame])+20>frame)return false;
    H *p=mem+mem[frame];
    for(U pos:{4u,6u,12u,16u}) {
        const U add=pos<12?pos+4:pos+2;
        U low=U(p[pos])+p[add];
        p[pos]=H(low);
        p[pos+1]=H(p[pos+1]+p[add+1]+(low>>16));
    }
    r[1]=0;r[2]=mem[frame]+17;r[3]=p[16];r[4]=p[17];
    sr=(sr&63)|UNSP_Z;
    return true;
}

// One object: the cartridge has already resolved the texture reference,
// transformed the position and multiplied the tile offset. Pack its four
// main words and one extended word into the two guest DMA source lists.
unsigned emit_object(U *r,H *mem,U &sr,U &sb) {
    U frame=r[5];
    if(frame>=RAM-39 || (r[1]|r[2])>65535)return 0;
    H *bp=mem+frame;
    U desc=bp[38],main=bp[10],ext=bp[12];
    if(bp[39] || desc<frame+40 || desc>=RAM-13 || bp[11] || bp[13] ||
       !main || main+4>frame || !ext || ext>=frame)return 0;
    U src=(bp[0]|(U(bp[1])<<16))+3;
    if(src<BOOT || src>=0x400000)return 0;
    U attr=read16(src),flags=mem[desc+11],fx=mem[desc+13];
    U addr=(r[1]|(r[2]<<16))+(bp[28]|(U(bp[29])<<16));
    r[1]=H(addr);
    bp[21]=bp[19]=H(addr>>3);bp[20]=H(addr>>19);
    bp[22]=(bp[17]&1023)|(flags<<10);
    bp[23]=(bp[18]&1023)|((flags>>6)<<10);
    bp[30]=(attr&0x8fff)|(flags&0x3000);
    const bool blend=((fx>>2)&127)<=63;
    bp[31]=blend;
    bp[24]=(bp[30]&0x30f3)|(blend<<14)|((fx&3)<<2)|
           ((bp[7]&15)<<8)|((((bp[7]>>8)-1u)>>1)<<15);
    bp[25]=(bp[20]&127)|(((fx>>2)&63)<<8)|(flags&0xc000);
    memcpy(mem+main,bp+21,4*sizeof(H));
    mem[ext]=bp[25];bp[10]+=4;bp[12]++;
    r[2]=bp[25];r[3]=ext+1;r[4]=0;sr=(sr&63)|UNSP_Z;sb=0;
    return blend?215:216;
}

// Fixed-point non-restoring scale helper. Consume only complete iterations.
// Each branch has a different cost. Leave rounding and sign to the ROM.
static unsigned scale_steps(U *r,H *mem,U &sr,unsigned left) {
    if(r[5]>=RAM-17 || r[5]<2 || r[0]+1!=r[5])return 0;
    H *bp=mem+r[5];
    unsigned n=bp[1],used=0;
    if(n>=56)return 0;
    uint64_t num=load_quad(bp+10),den=load_quad(bp+14),q=load_quad(bp+3);
    unsigned subtract=H(r[1])!=0,positive=0;
    do {
        uint64_t diff=subtract?num-den:num+den;
        positive=(diff>>63)==0;
        num=diff<<1;
        q=(q<<1)|positive;
        used+=44+subtract+positive;
        subtract=positive;
        ++n;
    } while(n<56 && used+46<=left);
    bp[-1]=H((num>>49)|((1u-positive)<<15));
    memcpy(bp+10,&num,sizeof num);memcpy(bp+3,&q,sizeof q);
    bp[1]=n;bp[2]=positive;
    r[1]=n==56?n:positive;r[2]=bp[5];r[3]=bp[4];r[4]=bp[3];
    sr=nzsc(sr,n,55^0xffff,n+(55^0xffff)+1);
    if(n<56)sr=nz(sr,positive);
    return used-(n==56?2:0);
}

// The two common unkeyed channels in a sprite transform. The guest uses
// a jump table, so also verify its selected entry and leave all animated
// channels to the ordinary interpreter.
static unsigned constant_channel(U *r,H *mem,const H *code,U ip,bool wide,U &sb) {
    U sp=r[0],locals=wide?8:6;
    if(sp<locals+21 || sp>=RAM-6)return 0;
    H *bp=mem+sp-locals;
    U ptr=mem[sp+3],words=wide?19:15;
    if(!ptr || mem[sp+4] || ptr+words>sp-locals-21 || mem[ptr])return 0;
    U sub=ip-(wide?0x169:0x170);
    const H *program=code+(sub-BOOT);
    U table=program[0x62]|(U(program[0x63]&63)<<16);
    if(table-BOOT>=PINNED/2-1 || code[table-BOOT]!=H(sub+0x7c) ||
       code[table-BOOT+1]!=((sub+0x7c)>>16))return 0;
    H *p=mem+ptr,*nested=bp-19;
    U ret=ip+(wide?0x6b:0x6a);
    bp[locals]=r[5];
    bp[-1]=mem[sp+6];bp[-2]=mem[sp+5];bp[-3]=0;bp[-4]=ptr;
    bp[-5]=H(ret);bp[-6]=ret>>16;bp[-7]=sp-locals;
    std::fill_n(nested,6,H(0));
    nested[6]=H(table);nested[7]=table>>16;
    nested[-1]=H(sub+0x7c);nested[-2]=(sub+0x7c)>>16;
    bp[2]=bp[3]=0;
    if(wide) {
        r[1]=p[15]=bp[0]=p[9];r[2]=p[16]=bp[1]=p[10];
        p[17]=mem[sp+5];p[18]=mem[sp+6];sb=0;
        r[3]=0;r[4]=ptr+16;
        return 135;
    }
    U x=p[8];
    bp[0]=H(x<<8);bp[1]=H(int16_t(x)>>8);
    p[13]=mem[sp+5];p[14]=mem[sp+6];p[1]=x;
    r[1]=x;r[2]=mem[sp+6];r[3]=ptr+1;r[4]=0;sb=0;
    return 144;
}

// Per-cell signed offsets in the same four-word record as the tile index.
// Resolve the pair with one lookup. Leave clipping to the guest.
bool place_object(U *r,H *mem,U &sr,U scroll) {
    U frame=r[5];
    if(frame>=RAM-39 || scroll+1>=frame)return false;
    H *bp=mem+frame;
    U desc=bp[38];
    if(bp[39] || desc<frame+40 || desc>=RAM-10)return false;
    U src=(bp[0]|(U(bp[1])<<16))+1;
    const H *ptr=rom_run(src,2);
    if(!ptr)return false;
    bp[15]=H(U(ptr[0])*bp[5]);bp[16]=H(0u-U(ptr[1])*bp[6]);
    bp[17]=H(mem[desc+9]+bp[15]+mem[scroll]);
    H y=H(bp[16]-mem[desc+10]+mem[scroll+1]);
    r[3]=scroll+1;r[4]=bp[18]=H(y+240);
    sr=nzsc(sr&63,y,240,y+240);
    return true;
}

// Advance the four-word cell pointer. Both the visible and clipped paths
// end here. The guest sees the flags from the high half of the addition.
static void advance_cell(U *r,H *bp,U &sr) {
    U lo=bp[0]+4,hi=bp[1],sum=hi+(lo>>16);
    r[3]=bp[0]=H(lo);r[4]=bp[1]=H(sum);
    sr=nzsc(sr,hi,0,sum);
}

// Walk the menu's cell list until a visible cell needs its texture, the
// guest hits either limit, or we can no longer guarantee a whole pass.
// In particular, preserve the post-decrement and per-ROM sprite limit.
__attribute__((noinline))
unsigned menu_cells(U *r,H *mem,U &sr,const H *p,U &ip,U &at,int &cost,unsigned left) {
    const U frame=r[5],counter=p[12],head=ip;
    if(frame>=RAM-39 || counter>=frame)return 0;
    H *bp=mem+frame;
    unsigned used=0;
    do {
        H n=H(bp[4]-1);
        if(n&0x8000) {
            r[4]=bp[4]=n;sr=nzsc(sr,n,65535,n+65536u);
            ip=head+0x220;at=head+6;cost=5;
            return used+7;
        }
        U filled=mem[counter],limit=p[15];
        if(filled>limit) {
            r[4]=filled;bp[4]=n;bp[14]=0;
            sr=nzsc(sr&63,filled,limit^65535,filled+(limit^65535)+1);
            ip=head+0x220;at=head+17;cost=5;
            return used+14;
        }
        // No guest writes on failure. The descriptor and both scroll
        // words are disjoint from the BP locals, as checked by place_object.
        if(bp[38]>=RAM-13 || !place_object(r,mem,sr,p[19+28]))break;
        bp[4]=n;
        used+=13+43+11;
        U field=9;
        bool clipped=false;
        if(mem[bp[38]+13]&0x200) {
            int x=int16_t(bp[17]),y=int16_t(bp[18]);
            field=bp[17];used+=5;
            if(x<int16_t(-64-bp[2]))clipped=true;
            else {
                used+=5;
                if(x>int16_t(bp[2]+63))clipped=true;
                else {
                    field=bp[18];used+=4;
                    if(y<int16_t(-bp[3]))clipped=true;
                    else {used+=5;clipped=y>int16_t(bp[3]+127);}
                }
            }
        }
        bp[14]=clipped;
        if(!clipped) {
            r[3]=field;r[4]=0;sr=(sr&63)|UNSP_Z|UNSP_C;
            at=head+101;ip=head+104;cost=4;
            return used+3;
        }
        advance_cell(r,bp,sr);
        at=head+0x21e;cost=5;
        used+=6+7;
    } while(left-used>=99);
    return used;
}

// Most of the sixteen menu records are empty. Check both words for each
// slot and keep all the BP temporaries. Stop at the first live record.
__attribute__((noinline))
static unsigned menu_slots(U *r,H *mem,U &sr,U &sb,U &ip,U &at,int &cost,unsigned left) {
    U frame=r[5];
    if(frame>=RAM-66)return 0;
    H *bp=mem+frame;
    unsigned used=0;
    while(bp[3]<16 && left-used>=43) {
        U row=bp[1]+4*bp[3]+1;
        if(bp[2] || row+3>=frame)break;
        r[3]=row+3;sb=0;
        bp[4]=row;bp[5]=0;
        r[2]=bp[6]=mem[row+2];
        bp[7]=mem[row+3];bp[66]=bp[6];
        r[4]=bp[7]?bp[7]:bp[6];
        used+=bp[7]?33:38;
        if(r[4]) {
            sr=nzsc(sr&63,r[4],65535,r[4]+65536u);
            at=ip+(bp[7]?34:41);ip+=44;cost=4;
            return used;
        }
        r[4]=++bp[3];sr=nzsc(sr&63,r[4]-1,1,r[4]);
        at=ip+0x480;cost=5;
        used+=5;
    }
    return used;
}

// Inline the four-word comparison used to find a free slot. The guest
// call frame is observable after return, even when the first word differs.
__attribute__((noinline))
static unsigned menu_find(U *r,H *mem,U &sr,const H *p,U &ip,U &at,int &cost,unsigned left) {
    U frame=r[5],needle=p[5];
    if(frame<11 || frame>=RAM-3 || r[0]+1!=frame || needle+4>frame-6)return 0;
    H *bp=mem+frame;
    unsigned used=0;
    while(bp[2]<16 && bp[0]+4u<=frame-6 && left-used>=61) {
        U row=bp[0],i=0;
        while(i<4 && mem[needle+i]==mem[row+i])++i;
        bp[-1]=4;bp[-2]=row;bp[-3]=needle;
        bp[-4]=H(ip+19);bp[-5]=(sr&0xfc00)|((ip+19)>>16);bp[-6]=frame;
        r[1]=i!=4;r[2]=needle+i+(i!=4);r[3]=row+i+(i!=4);
        if(i==4) {
            r[4]=0;sr=(sr&0xfc3f)|UNSP_Z|UNSP_C;
            at=ip+21;ip+=22;cost=2;
            return used+55;
        }
        bp[0]=row+4;
        r[3]=row+4;
        r[4]=++bp[2];sr=nzsc(sr,r[4]-1,1,r[4]);
        at=ip+(p[2]==0xbe2b?45:37);cost=4;
        used+=40+i*7;
    }
    return used;
}

// The resource list is in the immutable program window. Only batch
// misses, leaving the sentinel, successful lookup and return to the VM.
static unsigned scan_resources(U *r,H *mem,U &sr,const H *code,unsigned left) {
    U frame=r[5];
    if(frame>=RAM-5)return 0;
    H *bp=mem+frame;
    U ptr=bp[0]|(U(bp[1])<<16),key=bp[5];
    unsigned used=0;
    while(ptr-BOOT<PINNED/2 && left-used>=20) {
        U id=code[ptr-BOOT];
        if(id==0xfff0 || id==key)break;
        ptr+=11;
        used+=20;
    }
    if(used) {
        U page=(ptr-11)>>16;
        r[3]=bp[0]=H(ptr);r[4]=bp[1]=ptr>>16;
        sr=nzsc((sr&63)|(page<<10),page,0,ptr>>16);
    }
    return used;
}

// Resolve a descriptor from the guest's eight-word resource record.
// The three-word texture header is still read through the mapped bus.
bool menu_record(U *r,H *mem,U &sr,U &sb,U ip,U base) {
    U frame=r[5];
    if(frame<8 || frame>=RAM-9 || r[0]+1!=frame || frame-5==audio_sp)return false;
    H *bp=mem+frame;
    U dst=bp[7],row=base+8u*bp[1];
    if(bp[8] || dst<frame+10 || dst>=RAM-8 || row+8>frame-7)return false;
    H *rec=mem+row;
    U src=(rec[6]|(U(rec[7])<<16))+3u*bp[0];
    if(src<BOOT || src>=0x3ffffe || H(src)==65535)return false;
    H *out=mem+dst;
    out[8]=bp[9];
    bp[2]=rec[6];bp[3]=rec[7];
    bp[-1]=0;bp[-2]=bp[0];bp[-3]=0;bp[-4]=3;
    bp[-5]=H(ip+33);bp[-6]=UNSP_Z|(ip>>16);bp[-7]=frame;
    out[0]=H(src);out[1]=H(src>>16);
    U a=(rec[4]|(U(rec[5])<<16))+4u*read16(src);
    U b=(rec[2]|(U(rec[3])<<16))+4u*read16(src+2);
    out[2]=H(a);out[3]=H(a>>16);out[4]=H(b);out[5]=H(b>>16);
    r[1]=out[6]=rec[0];r[2]=out[7]=rec[1];
    r[3]=0;r[4]=dst+7;sb=0;sr=(sr&63)|UNSP_Z;
    return true;
}

// Walk only ordinary RAM entries. A match resumes at the guest's own
// visibility test. Both layouts use the same 34-word stride.
unsigned menu_children(U *r,H *mem,U &sr,U &ip,U &at,int &cost,U left) {
    U frame=r[5];
    if(frame<8 || frame>=RAM-34 || r[0]+1!=frame || frame-5==audio_sp)return 0;
    H *bp=mem+frame;
    U node=bp[0];
    if(bp[1] || node+22>frame-7 || mem[node+21])return 0;
    U list=mem[node+20];
    if(list+12>frame-7 || mem[list+5] || mem[list+11])return 0;
    U off=model==DV_25?2:4,tmp=model==DV_25?14:18;
    H *idx=bp+off,*t=bp+tmp;
    U used=0;
    while(!idx[1] && idx[0]<mem[list+4] && left-used>=98) {
        U child=mem[list+10]+34u*idx[0];
        if(child+32>frame-7)break;
        t[0]=mem[list+4];t[1]=0;t[2]=idx[0];t[3]=0;
        t[4]=mem[list+10];t[5]=0;
        bp[-1]=0;bp[-2]=idx[0];bp[-3]=0;bp[-4]=34;
        bp[-5]=H(ip+54);bp[-6]=UNSP_Z|(ip>>16);bp[-7]=frame;
        r[1]=idx[2]=child;r[2]=idx[3]=0;
        t[6]=mem[child+30];t[7]=t[15];
        bool high=mem[child+31]==t[16];
        if(high && t[6]==t[15]) {
            r[3]=r[4]=t[6];sr=(sr&63)|UNSP_Z|UNSP_C;
            at=ip+79;ip+=80;cost=2;return used+90;
        }
        r[3]=++idx[0];r[4]=0;sr=(sr&63)|UNSP_Z;
        at=ip+166;cost=5;used+=high?98:94;
    }
    return used;
}

// Resolve a proportional glyph's metric without caching text or font
// contents. The slot and metric must belong to ordinary RAM and ROM.
bool glyph_offset(H *bp,U frame,U node,U id,U &address,U &value) {
    U desc=bp[node];
    if(bp[node+1] || desc<frame+node+2 || desc>=RAM-16 || !id || id>0x7fff)return false;
    U font=ram[desc+6]|(U(ram[desc+7])<<16);
    if(!ram[desc+7] || font>=0x400000)return false;
    address=font+2*id+3;
    if(address>=0x400000)return false;
    value=read16(address);
    return true;
}

// Sum advances for a label. The 25th keeps its signed first advance,
// while the D-3 and D-Ark adjust negative values before the shift.
unsigned text_advance(U *r,H *mem,U &sr,U &sb) {
    U frame=r[5],node=model==DV_25?14:13;
    if(frame>=RAM-node-1)return 0;
    H *bp=mem+frame,*t=bp+node-12;
    U id=t[3],addr,metric;
    if(!glyph_offset(bp,frame,node,id,addr,metric))return 0;
    H width=H(bp[0]+metric);
    t[4]=mem[bp[node]+6];t[5]=width;
    unsigned used=48;
    if(node==13) {
        used+=3;
        if(width&0x8000) {++width;used+=3;}
    }
    t[1]=width;
    bool first=t[2]!=0;
    U add=first?H(int16_t(width)>>1):width;
    U last=t[0],sum=last+add;
    t[0]=t[6]=H(sum);t[2]=0;
    r[1]=0;r[2]=2*(id-1);r[3]=H(addr);r[4]=0;
    sb=first?(width&1)<<3:0;
    sr=nz(nzsc((sr&63)|((addr>>16)<<10),last,add,sum),0);
    return used+(first?2:0);
}

// Position the centre of a glyph in one of the two label layouts.
unsigned text_center(U *r,H *mem,U &sr,U &sb,const H *p) {
    U frame=r[5],node=p[0]&63,base=p[13]&63,tmp=p[20]&63;
    if(frame>=RAM-node-1)return 0;
    H *bp=mem+frame;
    U id=bp[22],addr,metric;
    if(!glyph_offset(bp,frame,node,id,addr,metric))return 0;
    U desc=bp[node],round=base!=23;
    H width=H(mem[desc+14]+mem[desc+16]);
    bp[base]=width;bp[tmp]=mem[desc+6];
    H total=H(width+metric+round);
    bp[tmp+1]=total;
    bool negative=total&0x8000;
    H adjusted=H(total+negative),half=H(int16_t(adjusted)>>1);
    U old=bp[3],sum=old+half;
    bp[tmp+2]=half;bp[tmp+3]=bp[3]=H(sum);
    r[1]=0;r[2]=2*(id-1);r[3]=H(addr);r[4]=H(sum);
    sb=(adjusted&1)<<3;
    sr=nzsc((sr&63)|((addr>>16)<<10),half,old,sum);
    return 58+round+2*negative;
}

static unsigned normalise(U *r,H *bp) {
    bp[0]=r[5];
    U hi=bp[4];r[4]=hi;
    if(hi&0x8000) {r[1]=0;return 9;}
    r[2]=__builtin_clz((hi<<1)|1u)-16;
    if(hi) {r[1]=1+r[2];return 13;}
    U low=bp[3];r[4]=low;
    if(low&0x8000) {r[1]=16;return 16;}
    r[2]=__builtin_clz((low<<1)|1u)-16;
    r[1]=17+r[2];return 18;
}

// Copy one 2x3 matrix. Keep the final loop counter and the
// last input at BP+8, even when a later helper reuses the stack.
bool copy_matrix(U *r,H *mem,U &sr) {
    if(r[5]>=RAM-8)return false;
    H *bp=mem+r[5];
    U src=bp[0]|(U(bp[1])<<16),dst=bp[2];
    if(bp[3] || bp[4] || bp[5] || bp[6]!=12 || bp[7] || !dst || dst+12>r[5])return false;
    if(src && src+12<=r[5] && src<RAM) {
        for(U i=0;i<12;++i)mem[dst+i]=mem[src+i];
    } else if(src-BOOT<=PINNED/2-12)memcpy(mem+dst,boot+2*(src-BOOT),24);
    else return false;
    bp[4]=12;bp[6]=0;bp[8]=mem[dst+11];
    r[1]=12;r[2]=r[3]=r[4]=0;sr=(sr&63)|UNSP_Z|UNSP_C;
    return true;
}

static U pair(const H *p) {return p[0]|(U(p[1])<<16);}
static void put_pair(H *p,U v) {p[0]=H(v);p[1]=H(v>>16);}

// 16.16 affine operations. The compiler performs four signed products,
// discarding the low 16 bits of EACH product before addition. Emulate
// that rounding and preserve the final multiply/shift stack footprint.
unsigned affine(U *r,H *mem,U ip,U &sb) const {
    const bool point=ip==draw.point,resize=ip==draw.resize;
    U sp=r[0],locals=point?16:resize?4:12;
    if(sp<locals+15 || sp>=RAM-8)return 0;
    H *bp=mem+sp-locals;
    U at=mem[sp+(point?5:3)],dst=mem[sp+3],v=mem[sp+7];
    U floor=sp-locals-15;
    if(!at || at+12>floor || mem[sp+(point?6:4)])return 0;
    if(point && (!v || mem[sp+8] || v+4>floor || !dst || mem[sp+4] || dst+4>floor))return 0;
    H *matrix=mem+at;
    H *xy=point?mem+v:mem+sp+5;
    U x=pair(xy),y=resize?x:pair(xy+2);
    U slots=point?241:resize?197:223;
    uint64_t product=0;
    auto scale=[&](U a,U b) {
        product=uint64_t(int32_t(a))*uint64_t(int32_t(b));
        slots+=24+18*bool(H(a))+19*bool(a>>16)+10*(a>>31)+38+!(product>>63);
        return U(product>>16);
    };
    const U m0=pair(matrix),m1=pair(matrix+2),m2=pair(matrix+4);
    const U m3=pair(matrix+6),m4=pair(matrix+8),m5=pair(matrix+10);
    const U ax=scale(m0,x),bx=scale(m1,y);
    const U ay=point?scale(x,m3):scale(m3,x),by=scale(m4,y);
    const U px=m2+ax+bx,py=m5+ay+by;
    mem[sp]=r[5];
    if(point) {
        put_pair(bp,px);put_pair(bp+2,py);
        put_pair(bp+4,m2);put_pair(bp+6,ax);
        put_pair(bp+8,m5);put_pair(bp+10,ay);
        put_pair(mem+dst,px);put_pair(mem+dst+2,py);
        r[3]=0;r[4]=dst+3;
    } else if(resize) {
        put_pair(matrix,ax);put_pair(matrix+2,bx);
        put_pair(matrix+6,ay);put_pair(matrix+8,by);
        r[3]=at+9;r[4]=0;
    } else {
        put_pair(bp,m2);put_pair(bp+2,ax);
        put_pair(bp+4,m5);put_pair(bp+6,ay);
        put_pair(matrix+4,px);put_pair(matrix+10,py);
        r[3]=at+11;r[4]=0;
    }
    H *last=mem+sp-4;
    last[0]=H(m4);last[1]=last[2]=H(0u-(m4>>31));last[3]=H(product);
    r[1]=H(resize?by:py);r[2]=(resize?by:py)>>16;
    sb=(y>>28);
    memcpy(bp-15,&product,sizeof product);
    bp[-11]=bp[-8]=sp-locals;
    bp[-10]=nz(ip>>16,m4);
    bp[-9]=0;
    bp[-7]=nz(ip>>16,U(product));
    bp[-6]=H(ip+(point?221:resize?196:214));
    bp[-5]=H(by);bp[-4]=bp[-3]=H(by>>16);bp[-2]=H(0u-U(product>>63));bp[-1]=16;
    return slots;
}

// Resolve a grid cell from the sprite catalogue. Only mapped ROM
// headers and RAM descriptors outside the scratch frame qualify. Leave
// unusual segment carries and audio returns to the ordinary decoder.
bool cell_address(U *r,H *mem,U &sr,U &sb) {
    U sp=r[0];
    if(sp<3 || sp>=RAM-5 || sp+2==audio_sp)return false;
    H *bp=mem+sp-2;
    U desc=bp[5];
    if(bp[6] || !desc || desc>=RAM-3 || (desc+3>=sp-2 && desc<=sp))return false;
    U header=mem[desc]|(U(mem[desc+1])<<16);
    if(header<BOOT || header>=0x3fffff)return false;
    U grid=read16(header+1);
    U cells=H((grid&255)*(grid>>8)*U(bp[7]));
    U base=mem[desc+2]|(U(mem[desc+3])<<16);
    U addr=base+(cells<<2);
    bp[2]=r[5];bp[0]=H(base);bp[1]=base>>16;
    r[1]=H(addr);r[2]=addr>>16;r[3]=cells>>14;r[4]=H(cells<<2);
    sr=bp[3];sb=cells>>14;r[0]+=2;
    return true;
}

// Prepare one sprite group, once per visible (or culled) menu entry.
// The sizes table is read from pinned ROM. Resolve complete words before
// writing anything, so a rejected span is safe to retry in the interpreter.
unsigned setup_group(U *r,H *mem,U &sr,U &sb,const H *program) {
    U frame=r[5];
    if(frame>=RAM-39 || r[0]+4!=frame)return 0;
    H *bp=mem+frame;
    U desc=bp[38],src=r[1]|(r[2]<<16);
    if(bp[39] || desc<frame+40 || desc>=RAM-13 || src<BOOT || src>=0x3ffffd)return 0;
    U head=mem[desc]|(U(mem[desc+1])<<16);
    if(head<BOOT || head>=0x3fffff)return 0;
    U count=program[0x92],main=program[0x97],ext=program[0xa3];
    if(count>=frame || main>=frame || ext>=frame)return 0;
    U index=mem[count];
    if(index>=128)return 0;
    U table=program[0x70]|(U(program[0x71]&63)<<16);
    if(table<BOOT || table-BOOT>PINNED/2-16)return 0;
    U attr=read16(src+3),grid=read16(head+1),flags=mem[desc+13];
    U wx=(attr>>4)&3,hy=(attr>>6)&3;
    U size=reinterpret_cast<const H *>(boot)[table-BOOT+hy*4+wx];
    bp[0]=r[1];bp[1]=r[2];
    bp[2]=4u<<wx;bp[3]=4u<<hy;
    bp[4]=(grid&255)*(grid>>8);
    bp[5]=bp[26]=flags&1?0xffff:1;
    bp[6]=bp[27]=flags&2?0xffff:1;
    bp[7]=0xffff;
    bp[32]=2*((attr&3)+1);bp[33]=0;bp[34]=wx;
    bp[8]=H(size*bp[32]);bp[9]=0;
    bp[10]=main+4*index;bp[11]=0;bp[12]=ext+index;bp[13]=0;
    r[0]+=3;r[1]=ext;r[2]=r[3]=0;r[4]=bp[12];
    sr=nzsc(sr&63,0,0,0);sb=0;
    return 157+bool(flags&1)+bool(flags&2);
}

// The descriptor for the next DMA entry is built in ordinary guest
// RAM. This is the straight-line path before the guest palette lookup.
bool prepare_effect(U *r,H *mem,U &sr,U &sb,U tmp) {
    const U frame=r[5];
    if(frame>=RAM-39 || !tmp || tmp+3>=frame)return false;
    const H *bp=mem+frame;
    U desc=bp[38],src=bp[0]|(U(bp[1])<<16);
    if(bp[39] || desc<frame+40 || desc>=RAM-14 || src<BOOT || src>=0x3ffffd)return false;
    U flags=mem[desc+13],fx=mem[desc+14],attr=read16(src+3);
    mem[tmp]=((flags>>10)&2)|((flags>>8)&4)|((attr&3)<<11)|
             ((fx&3)<<3)|((fx&0xfc)<<3);
    mem[tmp+1]=(mem[desc+12]>>8)|(fx&0xff00);
    mem[tmp+2]=mem[desc+4];mem[tmp+3]=mem[desc+5];
    r[2]=desc+14;r[3]=tmp+1;r[4]=mem[tmp+1];
    sr=nz(sr&63,tmp+1);sb=0;
    return true;
}

// Each of two menu passes copies a local transform (12 words) through
// a temporary at BP+scratch. Preserve that temporary and forward copy
// order, including partial iterations at either end of a worker slice.
unsigned stage_matrix(U *r,H *mem,U &sr,U start,U scratch,unsigned budget) {
    U frame=r[5];
    if(frame>=RAM-scratch || scratch<=start+7)return 0;
    H *bp=mem+frame+start;
    if(bp[3] || bp[5] || bp[7] || !bp[6])return 0;
    U i=bp[4],n=std::min<U>(bp[6],budget/37);
    U src=(bp[0]|(U(bp[1])<<16))+i,dst=bp[2]+i;
    if(!src || !dst || dst+n>frame || i+n>65535 || n>PINNED/2)return 0;
    const H *data;
    if(src<frame && src+n<=frame)data=mem+src;
    else if(src-BOOT<=PINNED/2-n)data=reinterpret_cast<const H *>(boot)+(src-BOOT);
    else return 0;
    U v=0;
    for(U j=0;j<n;j++)mem[dst+j]=v=data[j];
    mem[frame+scratch]=v;
    r[1]=bp[4]=i+n;r[2]=0;r[3]=bp[6]=bp[6]-n;r[4]=r[3];
    sr=nzsc(sr&63,r[3],65535,r[3]+65536);
    return 37*n;
}
