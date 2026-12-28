// SPDX-License-Identifier: GPL-3.0-or-later
// D-Ark list and transform preparation. Each entry is enabled only by a
// matching program span. A successful call leaves even the scratch words
// and the last instruction cost visible, as the interpreter would.

// Set up the descriptor search and the two bank walks. Stop before the
// first comparison or bit test. The guest still selects the actual slot.
__attribute__((noinline))
static U ark_begin(U *r,H *mem,U &sr,U &sb,const H *code,
                   U &ip,U &at,int &cost,U left) {
    const U sp=r[0];
    if(sp<0x1020 || sp>=RAM-25)return 0;
    H *p=mem+sp;
    if(ip==0x3951e) {
        const U bit=mem[0xffc]&1;
        p[0]=H(r[5]);p[-2]=3-bit;p[-3]=1-bit;
        p[-5]=p[-7]=p[-8]=0;p[-6]=1;
        p[-9]=0x954f;p[-10]=3;
        r[0]=sp-11;r[5]=sp-7;r[3]=0;r[4]=sp-8;
        ip=0x39582;sr=3;at=0x3954d;cost=9;
        return 39;
    }
    const bool reserve=ip==0x395d2;
    const U index=p[3],used=reserve?62:44;
    if(index>1 || left<used)return 0;
    const U base=reserve?0xd7a:0xd7b;
    p[0]=H(r[5]);
    p-=reserve?22:6;
    if(reserve) {
        p[0]=mem[0xffc]>>11;
        p[1]=code[0x6ffa4-BOOT+p[0]];
        p[6]=H(base);p[7]=0;
        sr=0x1803;
    } else {
        p[3]=H(base);p[4]=0;sr&=0xfc00;
    }
    r[5]=p-mem;r[0]=r[5]-1;
    ip=reserve?0x395ef:0x3958b;
    // The addresses, index and bounds required by ark_bank are now valid.
    ark_bank(r,mem,sr,sb,ip,37,reserve?1:0);
    ip+=22;at=ip-1;cost=6;
    return used;
}

// Walk the live child table until the next handler call. Entry pointers
// may reference guest RAM above or below the frame. Reject aliasing with
// the stack, unsupported object kinds, I/O and segment crossings.
__attribute__((noinline))
static U ark_child(U *r,H *mem,U &sr,U &sb,const H *code,
                   U &ip,U &at,int &cost,U left) {
    const U bp=r[5];
    if(bp<6 || bp>=RAM-12 || r[0]+1!=bp)return 0;
    H *p=mem+bp;
    const U list=p[11],i=p[0];
    if(p[12] || p[1] || !list || list+19>=RAM || (list<bp+8 && list+19>=bp-4))return 0;
    const U count=mem[list+15];
    if((count|i)&0x8000)return 0;
    U kind=0,entry=0,used=27;
    if(i<count) {
        const U base=pair(mem+list+18);
        if(!base || base>=RAM-1 || base+2*i>=RAM-1)return 0;
        const U ptr=base+2*i;
        if(ptr<bp+8 && ptr+1>=bp-4)return 0;
        entry=pair(mem+ptr);
        if(!entry || (entry<bp+8 && entry+1>=bp-4))return 0;
        if(entry<RAM-1)kind=(mem[entry]>>11)&3;
        else if(entry-BOOT<PINNED/2-1)kind=(code[entry-BOOT]>>11)&3;
        else return 0;
        if(kind==3)return 0;
        used=kind==1?64:kind==2?76:88;
        if(left<used)return 0;
    }
    p[4]=0;p[5]=H(count);p[6]=H(i);p[7]=0;sb=0;
    if(i>=count) {
        r[3]=count;r[4]=i;
        sr=nzsc(0,count,65535-i,count+65536-i);
        at=ip+28;ip+=127;cost=5;
    } else {
        put_pair(p+2,entry);put_pair(p-2,entry);
        at=ip+(kind==1?93:kind==2?104:115);
        ip=0x10000u|code[at+1-BOOT];
        r[1]=0;r[2]=H(entry);r[3]=entry>>16;r[4]=bp-1;r[0]=bp-5;
        sr=p[-4]=H(1|((entry>>16)<<10));p[-3]=H(at+2);cost=9;
    }
    return used;
}

// Write both translation pairs and the three pointers passed to the
// affine helper. All four fields may change on every animation tick.
static bool ark_origin(U *r,H *mem,U &sr,U &ip,U &at) {
    U bp=r[5];
    if(bp<10 || bp>=RAM-34 || r[0]!=bp-1)return false;
    H *p=mem+bp;
    U src=p[33];
    if(p[34] || !src || src+118>=bp-8)return false;
    U dest=src+112;
    mem[dest]=H(r[1]);mem[dest+1]=H(r[2]);
    mem[dest+2]=mem[dest+3]=0;
    p[-6]=p[-2]=H(dest);p[-4]=H(dest+6);
    p[-5]=p[-3]=p[-1]=0;p[-8]=1;p[-7]=0x2236;
    r[0]=bp-9;r[1]=r[4]=0;r[2]=bp-1;r[3]=dest;
    sr=3;at=0x12234;ip=0x3581c;
    return true;
}

// Fast path for the positive angle calculation. Reproduce the returned
// 64-bit shift and the exact arguments of the following division.
// Negative, zero-divisor and wider operands stay with the interpreter.
static bool ark_angle(U *r,H *mem,U &sr,U &sb,U &ip,U &at) {
    const U bp=r[5];
    if(bp<12 || bp>=RAM-43 || r[0]+1!=bp)return false;
    H *p=mem+bp;
    const U x=p[40],lo=p[42],hi=p[43];
    if(p[41] || !hi || hi>=0x8000)return false;
    p[0]=p[10]=p[13]=p[-4]=H(lo);
    p[1]=p[14]=p[-3]=H(hi);p[2]=p[15]=H(x);
    p[3]=p[16]=p[-1]=p[-2]=p[-5]=p[-6]=p[35]=p[36]=0;
    p[33]=p[-8]=H(x<<12);p[34]=p[-7]=H(x>>4);
    p[-9]=H(ip+113);p[-10]=H(nz((sr&0xfc00)|4,p[33]));
    r[0]=bp-11;r[1]=hi;r[2]=r[3]=0;r[4]=p[33];sb=hi>>12;
    sr=(p[-10]&0xffc0)|5;at=ip+111;ip=ip==0x4bcdc?0x5fa92:ip==0x470c5?0x56598:0x51afa;
    return true;
}

static bool ark_angle_result(U *r,H *mem,U &sr,U &ip,U &at) {
    const U bp=r[5];
    if(bp<6 || bp>=RAM-20 || r[0]+1!=bp || r[3] || r[4] || r[2]>=0x7fff)return false;
    H *p=mem+bp;
    for(U j=0;j<4;++j)p[4+j]=p[17+j]=H(r[j+1]);
    p[-2]=p[4];p[-1]=p[5];
    r[0]=bp-3;r[3]=r[1];r[4]=r[2];r[2]=bp-1;
    sr&=0xfc00;ip+=42;at=ip-1; // CALL also probes the computation cache.
    return true;
}

// A palette can go straight to the next row if the effect flag or the
// global intensity is clear. Check both live words, including the shift
// register left by the first test.
static U ark_skip_fade(U *r,H *mem,U &sr,U &sb,U &ip,U &at) {
    if(r[5]>=RAM-5)return 0;
    H *p=mem+r[5];
    U ptr=p[4];
    if(!ptr || ptr>=RAM || p[5])return 0;
    U v=mem[ptr];
    if((v&2) && mem[0x1000]>=1024)return 0;
    r[3]=(v&2)?10:ptr;r[4]=0;
    sb=((v&1)<<3)|(sb>>1);
    sr=UNSP_Z|UNSP_C|3;
    at=(v&2)?0x39a35:0x39a2b;ip=0x39b6b;
    return v&2?16:9;
}

// The fade loop works on the guest palette before it is submitted to
// the display. Keep bit 15 and round each component separately.
__attribute__((noinline))
static U ark_shade(U *r,H *mem,U &sr,U &sb,U &ip,U &at,U left) {
    U bp=r[5];
    if(bp>=RAM-52)return 0;
    H *p=mem+bp;
    const U base=p[8],gain=p[48];
    if(p[9] || !base || base>=bp || p[10]>bp-base || gain>32)return 0;
    U n=std::min<U>(p[10],left/68),used=n*68;
    for(U j=0;j<n;++j) {
        U v=mem[base+j];
        auto fade=[gain](U x){x&=31;return x-((x*gain)>>5);};
        U a=fade(v>>10),b=fade(v>>5),c=fade(v);
        if(j+1==n){p[49]=H(v);p[50]=H(a);p[51]=H(b);p[52]=H(c);}
        mem[base+j]=H((v&0x8000)|(a<<10)|(b<<5)|c);
    }
    if(n) {
        U addr=base+n;
        p[8]=H(addr);p[10]-=n;
        r[1]=p[51]<<5;r[2]=addr;r[3]=0;r[4]=mem[addr-1];
        sr=UNSP_Z|3;sb=0;at=0x39abc;
    }
    if(!p[10] && left-used>=8) {
        p[10]=0xffff;r[4]=0xffff;
        sr=(sr&0xfc00)|3|UNSP_C|UNSP_Z;at=0x39abe;ip=0x39b6b;
        used+=8;
    }
    return used;
}

// Three argument lists built from the same live transform. Preserve the
// low-word addition carry and the final nibble of the signed 8-bit shift.
static U ark_transform_args(U *r,H *mem,U &sr,U &sb,U &ip,U &at,U left) {
    const U bp=r[5];
    const bool move=ip==0x12194 || ip==0x17e1b,scale=ip==0x121c8 || ip==0x17e4f;
    if(bp<10 || bp>=RAM-34 || r[0]+(move?7:5)!=bp)return 0;
    H *p=mem+bp;
    const U src=p[33];
    if(!src || src+118>=bp-8 || p[34])return 0;
    const H *m=mem+src;
    if(move) {
        if(left<45)return 0;
        p[-6]=H(src+118);p[-5]=0;
        put_pair(p-4,pair(m+29)+(U(m[5])<<16));
        put_pair(p-2,pair(m+48)+(U(m[6])<<16));
        r[1]=0;ip+=49;
    } else {
        U value=U(int16_t(m[scale?53:68]))<<8;
        ip+=scale?27:28;
        p[-4]=H(src+118);p[-3]=0;
        put_pair(p-2,value);
        sb=value>>28;
    }
    // Leave CALL to the interpreter so the existing cache sees this input.
    at=ip-1;sr=0;r[2]=p[-2];r[3]=p[-1];r[4]=bp-1;
    return move?45:24;
}

// A scene object can be recycled or initialized afresh. Return to the
// interpreter at the CALL, so even a modified fill routine runs normally.
static U ark_init_args(U *r,H *mem,U &sr,U &ip,U &at,int &cost,U left) {
    const U bp=r[5];
    if(bp<9 || bp>=RAM-10 || r[0]+1!=bp)return 0;
    H *p=mem+bp;
    if(!p[10]) {
        r[4]=0;sr=(sr&0xfc00)|UNSP_Z|UNSP_C;
        ip=0x28166;at=0x28105;cost=5;
        return 4;
    }
    if(left<18)return 0;
    p[-7]=H((sr&0xfc00)|2);p[-6]=0x811a;
    p[-5]=p[7];p[-4]=p[8];p[-3]=p[-1]=0;p[-2]=15;
    r[0]=bp-8;r[2]=15;r[3]=0;r[4]=bp-1;
    sr=p[-7];ip=0x4bdfc;at=0x28118;cost=9;
    return 18;
}

// Only the three fields below change. Resolve the destination again
// every time instead of retaining an object pointer across frames.
static bool ark_init_flags(U *r,H *mem,U &sr) {
    const U bp=r[5];
    if(bp>=RAM-8)return false;
    H *p=mem+bp;
    const U dst=p[7];
    if(!dst || p[8] || dst+14>=RAM || (dst+14>=bp && dst+11<=bp+8))return false;
    mem[dst+11]=H((mem[dst+11]&0xf03f)|0x800);
    mem[dst+13]=H((mem[dst+13]&0xfe03)|0x0d00);
    mem[dst+14]=H((mem[dst+14]&0xfffc)|2);
    r[2]=dst+14;r[3]=0;r[4]=mem[dst+14];sr=UNSP_Z;
    return true;
}

// Dimensions and flip signs. The source record is frequently on the
// caller's stack, so exclude just the local writes from both sources.
static U ark_dimensions(U *r,H *mem,U &sr,U &sb,const H *code) {
    const U bp=r[5];
    if(bp>=RAM-52)return 0;
    H *p=mem+bp;
    const U src=p[51];
    if(!src || p[52] || src+13>=RAM || (src<bp+36 && src+13>=bp))return 0;
    U ptr=pair(mem+src);
    if(ptr>=0x3fffff || (ptr+1>=bp && ptr+1<bp+36))return 0;
    ++ptr;
    U packed;
    if(ptr<RAM)packed=mem[ptr];
    else if(ptr-BOOT<PINNED/2)packed=code[ptr-BOOT];
    else return 0;
    const U flags=mem[src+13];
    r[2]=packed&255;r[3]=src+13;r[4]=0xffff;
    p[4]=H((packed&255)*(packed>>8));
    p[5]=p[34]=(flags&1)?0xffff:1;
    p[6]=p[35]=(flags&2)?0xffff:1;
    p[7]=0xffff;
    sr=UNSP_N|UNSP_C;sb=((packed>>5)&7)|((flags&1)<<3);
    return 52+(flags&1)+((flags>>1)&1);
}

// The two brightening passes use the same 5-bit rounding, once in place
// and once from a mapped palette. Leave the source, destination, temporary
// RGB words and flags as the last completed iteration left them.
__attribute__((noinline))
U ark_bright(U *r,H *mem,U &sr,U &sb,U &ip,U &at,U left) {
    const bool copy=ip==0x397f9;
    const U bp=r[5],stride=copy?73:68,tmp=copy?17:53;
    if(bp>=RAM-tmp-3)return 0;
    H *p=mem+bp;
    const U dst=p[8],gain=p[copy?16:48];
    if(!dst || p[9] || dst>=bp || p[10]>bp-dst || gain>32)return 0;
    U n=std::min<U>(p[10],left/stride);
    const H *src=mem+dst;
    if(copy && n) {
        U a=p[6]|(U(p[7])<<16);
        n=std::min<U>(n,BLOCK/2-(a&(BLOCK/2-1)));
        src=rom_run(a,n);
        if(!src || io_error)return 0;
        a+=n;p[6]=H(a);p[7]=H(a>>16);
    }
    U used=n*stride;
    if(n) {
        H v=0;
        for(U j=0;j<n;++j) {
            v=src[j];
            auto up=[gain](U c) {c&=31;return c+(((31-c)*gain)>>5);};
            mem[dst+j]=H((v&0x8000)|(up(v>>10)<<10)|(up(v>>5)<<5)|up(v));
        }
        const U last=mem[dst+n-1];
        p[tmp]=v;p[tmp+1]=(last>>10)&31;p[tmp+2]=(last>>5)&31;p[tmp+3]=last&31;
        p[8]=H(dst+n);p[10]-=n;
        r[1]=last&0x3e0;r[2]=dst+n;r[3]=0;r[4]=last;
        sr=UNSP_Z|3;sb=0;at=copy?0x39846:0x39b07;
    }
    if(!p[10] && left-used>=8) {
        p[10]=0xffff;r[4]=0xffff;sr=(sr&0xfc00)|UNSP_C|UNSP_Z|3;
        at=copy?0x39848:0x39b09;ip=copy?0x398db:0x39b6b;used+=8;
    }
    return used;
}

// The final samples of a verified music interrupt use a signed sample
// and an unsigned gain. Keep every guest port write and its order. Short
// slices, other routes and alternate mixing modes use single stepping.
__attribute__((noinline))
U ark_fifo(U *r,H *mem,U &sr,U &ip,U &at,int &cost,U left) {
    const U count=r[14],src=r[2];
    if(!audio_sp || !cpu.m_core->m_irq || mem[0x706] || (r[15]&0x60)!=0x40 ||
       !count || count>8 || (src+count!=0x87e && src+count!=0x9be) || src>=RAM-7)return 0;
    const bool done=left>=count*19-1;
    U n=done?count:left/19;
    if(!n)return 0;
    const U gain=mem[0x9be];
    for(U j=0;j<n;++j) {
        U product=gain*U(int16_t(mem[src+j]));
        H value=H(product>>16);
        mem[0x708]=value;
        write16(0x78f9,value);
        mem[0xd79]=value;
    }
    r[2]=src+n;r[3]=0;r[4]=mem[0x708];r[5]=gain;r[14]=count-n;
    sr=(sr&0xfc00)|UNSP_C|(done?UNSP_Z:0);
    if(done){at=0x9491;ip=0x9494;cost=4;}
    else {at=0x9492;cost=5;}
    return 19*n-done;
}

// Position a single cell in an evolution effect and stop at the callee.
// The guest chooses the running animation, the cell and its frame index.
__attribute__((noinline))
U ark_effect_cell(U *r,H *mem,U &sr,U &sb,U &ip,U &at,U left) {
    const U bp=r[5];
    if(bp<6 || bp>=RAM-43 || r[0]+1!=bp)return 0;
    H *p=mem+bp;
    const U desc=p[42],index=p[22],layer=p[5];
    if(!desc || p[43] || desc>=RAM-16 || (desc<=bp+43 && desc+16>=bp-4))return 0;
    H *obj=mem+desc;
    U used=41;
    if(p[6]) {
        if(!index || index>255 || left<103)return 0;
        const U base=obj[6]|(U(obj[7])<<16);
        if(!base || base>=(0x400000-516))return 0;
        const U ptr=base+2*(index-1)+5;
        if(ptr>=bp-4 && ptr<=bp+43)return 0;
        H value;
        if(ptr<RAM)value=mem[ptr];
        else if(ptr>=BOOT)value=read16(ptr);
        else return 0;
        p[23]=H(obj[14]+obj[16]);p[26]=obj[6];
        p[27]=H(value+p[23]);p[28]=H(int16_t(p[27])/2);
        p[3]=p[29]=H(p[3]+p[28]);
        r[1]=0;used=101-(obj[7]?3:0)+((p[27]&0x8000)?2:0);
    }
    p[16]=H(obj[10]+p[3]);p[17]=H(obj[11]+p[4]);
    p[19]=H((layer<<8)|((index-1)&255));sb=(layer>>8)&15;
    r[2]=p[-2]=H(bp+7);r[3]=p[-1]=0;r[4]=bp-1;r[0]=bp-5;
    sr=p[-4]=2;p[-3]=0xf55c;
    ip=0x28291;at=0x2f55a;
    return used;
}

// Prepare the child descriptor and its optional parent transform.
// Stop at CALL so the normal transform code still sees the guest stack.
static U ark_parent(U *r,H *mem,U &sr,U &ip,U &at,U left) {
    const U bp=r[5];
    if(bp<8 || bp>=RAM-36 || r[0]+1!=bp)return 0;
    H *p=mem+bp;
    const U base=p[33];
    if(!base || p[34] || base+137>=bp-6)return 0;
    const H *obj=mem+base;
    const U parent=obj[136];
    if(obj[137] || (obj[2]&0x8000) || (parent && !(obj[2]&0x0800)))return 0;
    const U n=parent?72:49;
    if(left<n || parent>0xffff-118)return 0;
    p[0]=obj[134];p[1]=obj[135];
    p[2]=p[12]=p[35];p[3]=p[13]=p[36];p[14]=H(parent);
    r[2]=bp-1;r[4]=0;
    if(parent) {
        r[0]=bp-7;r[3]=p[-2]=H(parent+118);p[-1]=0;
        p[-4]=H(base+118);p[-3]=0;
        p[-6]=1;p[-5]=0x2011;at=0x1200f;ip=0x3546f;
    } else {
        r[0]=bp-5;r[3]=p[-2]=H(base+118);p[-1]=0;
        p[-4]=1;p[-3]=0x202d;at=0x1202b;ip=0x35437;
    }
    sr=3;
    return n;
}

// Append this object to its current list. Keep the entry count and
// output pointer live, even if an animation swaps lists between frames.
static U ark_append(U *r,H *mem,U &sr,U &sb,U left) {
    const U bp=r[5];
    if(bp>=RAM-34)return 0;
    H *p=mem+bp;
    const U base=p[33];
    if(!base || p[34] || base+135>=bp)return 0;
    const H *obj=mem+base;
    const bool hidden=obj[2]&64;
    if(hidden) {
        sb=(obj[2]>>2)&15;sr=1|UNSP_Z|UNSP_C;
    } else {
        const U list=obj[134];
        if(left<66 || !list || obj[135] || list+19>=bp ||
           (list+19>=base && list<=base+135))return 0;
        const U i=mem[list+15];
        if(i>=0x4000 || mem[list+19] || !mem[list+18])return 0;
        const U dst=mem[list+18]+2*i;
        if(dst+1>=bp || (dst+1>=base && dst<=base+135) ||
           (dst+1>=list && dst<=list+19))return 0;
        mem[list+15]=H(i+1);
        mem[dst]=H(base);mem[dst+1]=0;
        p[27]=0;r[1]=0;r[2]=2*i;sr=1|UNSP_Z;sb=0;
    }
    p[4]=p[5]=0;r[3]=r[4]=0;
    return hidden?15:66;
}

// Pair the inverse factors before the fixed-point multiply. Preserve the
// sign extension, status word and the last four shifted bits.
static bool ark_factors(U *r,H *mem,U &sr,U &sb,U ip) {
    const U bp=r[5];
    if(bp<8 || bp>=RAM-34 || r[0]+1!=bp)return false;
    H *p=mem+bp;
    const U base=p[33];
    if(!base || p[34] || base+137>=bp-6)return false;
    const U parent=mem[base+136];
    if(!parent || mem[base+137] || parent+117>=bp-6)return false;
    const U v=mem[parent+117],x=H(256-mem[base+98]),y=H(256-v);
    r[1]=p[-3]=(x&0x8000)?65535:0;r[2]=p[-1]=(y&0x8000)?65535:0;
    r[3]=p[-4]=H(x);r[4]=p[-2]=H(y);
    r[0]=bp-7;sb=y>>12;
    sr=p[-6]=H(nz(nzsc(1,256,65535-v,256+65536-v),r[2]));
    p[-5]=H(ip+40);
    return true;
}

// Signed coordinates for the scale calculation. The original routine
// still performs the long shift and division after the call.
static bool ark_coord(U *r,H *mem,U &sr,U &sb) {
    const U bp=r[5];
    if(bp<9 || bp>=RAM-13 || r[0]+1!=bp)return false;
    H *p=mem+bp;
    const U base=p[12];
    if(!base || p[13] || base+135>=bp-7)return false;
    const U pair=mem[base+134];
    if(!pair || mem[base+135] || pair+3>=bp-7)return false;
    const U hi=mem[pair+3];
    r[4]=p[-5]=p[5]=mem[pair+2];r[2]=p[-4]=H(hi);
    r[3]=p[-3]=p[-2]=(hi&0x8000)?65535:0;
    r[1]=p[-1]=16;sb=hi>>12;p[-6]=0x23fc;p[-7]=H(nz(1,r[4]));
    r[0]=bp-8;sr=nz(6,r[4]);
    return true;
}

// The evolution sequence scans ordinary cell indices between control
// words. Leave every marker to the interpreter and stay in one mapping.
U ark_indices(U *r,H *mem,U &sr,U &ip,U &at,U left) {
    const bool scan=ip==draw.indices[1];
    const U bp=r[5],slot=scan?7:15;
    if(bp>=RAM-slot-1)return 0;
    H *p=mem+bp;
    U ptr=p[slot]|(U(p[slot+1])<<16);
    U n=std::min<U>(scan?left/25:1,BLOCK/2-(ptr&(BLOCK/2-1)));
    if(!n || !H(ptr+n))return 0;
    const H *src=rom_run(ptr,n);
    if(!src || io_error)return 0;
    U j=0;
    while(j<n && src[j] && src[j]<0xf000)++j;
    if(!j)return 0;
    const U val=src[j-1],addr=ptr+j;
    p[scan?1:4]=H(val);p[slot]=H(addr);
    r[1]=H(addr-1);r[2]=addr>>16;r[3]=H(addr);r[4]=val;
    const U rhs=0xffff-(scan?0xf000:0xf001);
    sr=nzsc((ip>>16)|((ptr>>16)<<10),val,rhs,val+rhs+1);
    at=ip+(scan?41:34);
    if(!scan)ip=at+1;
    return j*(scan?25:23);
}

// Another D-Ark object list with a different record size and list header.
// Only fold a valid, live entry. The loop exit and signed comparisons for
// large or negative indices, pointers outside RAM and aliasing stay scalar.
static bool ark_actor(U *r,H *mem,U &sr,U &ip,U &at,int &cost) {
    U bp=r[5],sp=r[0];
    if(bp>=RAM-24 || sp<8 || sp>=bp)return false;
    H *p=mem+bp;
    U list=p[23],index=p[0];
    if(!list || list+26>=sp-6 || p[24] || p[1] || mem[list+20] || mem[list+26])return false;
    U count=mem[list+19],base=mem[list+25],addr=base+147*index;
    if(count>0x7fff || index>=count || !base || addr+2>=sp-6)return false;
    p[6]=H(count);p[7]=0;p[8]=H(index);p[9]=0;p[10]=H(base);p[11]=0;
    mem[sp]=0;mem[sp-1]=H(index);mem[sp-2]=0;mem[sp-3]=147;
    mem[sp-4]=H(ip+45);mem[sp-5]=UNSP_Z|1;mem[sp-6]=H(bp);
    r[1]=p[2]=H(addr);r[2]=p[3]=0;r[3]=addr+2;r[4]=mem[addr+2]&1;
    sr=nzsc(0,r[4],65535,r[4]+65536);
    at=ip+60;ip+=r[4]?63:61;cost=r[4]?4:2;
    return true;
}

// One positive Newton step in the D-Ark transform library. Leave the
// convergence branch to the cartridge. The divider consumes guest slots
// including normalization and each subtraction. No floating point sqrt.
U ark_root_step(U *r,H *mem,U &sr,U &sb,unsigned left) const {
    const U bp=r[5];
    if(bp<24 || bp>=RAM-13 || r[0]+1!=bp)return 0;
    H *p=mem+bp;
    U value=pair(p+12),previous=pair(p);
    if(!value || !previous || ((value|previous)>>31))return 0;
    // Reserve the worst case for these exact positive operands before
    // touching the guest stack. The long path runs shift+1 iterations.
    int shift=__builtin_clz(previous)-__builtin_clz(value);
    if(left<26+(shift>0?118+27*(shift+1):96))return 0;
    U flags=nz(sr,previous>>16);
    p[-6]=H(flags);p[-5]=H(draw.root_step+11);
    put_pair(p-4,value);put_pair(p-2,previous);put_pair(p+2,previous);
    r[0]=bp-7;
    unsigned slots=ark_ratio(r,mem,flags,sb,left-26,draw.ratio);
    U sum=previous+(r[1]|(r[2]<<16));
    U step=(sum>>1)|(sum&0x80000000u);
    put_pair(p,step);put_pair(p+5,step);put_pair(p+7,previous);
    r[0]=bp-1;r[1]=H(sum);r[2]=sum>>16;r[3]=step>>16;r[4]=previous>>16;
    sb=((r[2]&1)<<3)|((sum&1)<<2)|((r[2]>>2)&3);
    sr=nz(sr&0xfc00,r[4]);
    return slots+26;
}

// Rotated cells reuse the ordinary descriptor and sprite limits. Preserve
// the post-decrement on either exit, even if there is nothing to draw.
unsigned turn_begin(U *r,H *mem,U &sr,U &ip,U &at,int &cost) {
    U base=r[5];
    if(base<=0x1011 || base>=RAM-22)return 0;
    H *p=mem+base;
    H n=H(p[4]-1);
    if(n&0x8000) {
        r[4]=p[4]=n;sr=nzsc(sr,n,65535,n+65536u);
        at=ip+6;ip=0x2891d;cost=5;return 7;
    }
    if(mem[0x1011]>127) {
        U i=mem[0x1011];
        r[4]=i;p[4]=n;p[20]=0;sr=nzsc(sr&63,i,65408,i+65409);
        at=ip+17;ip=0x2891d;cost=5;return 14;
    }
    U src=pair(p);
    if(src<BOOT || H(src)>=65534)return 0;
    const H *xy=rom_run(src+1,2);
    if(!xy)return 0;
    p[4]=n;p[20]=0;
    p[21]=H(U(xy[0])*p[5]);
    r[3]=H(U(xy[1])*p[6]);r[4]=p[22]=H(0u-r[3]);
    U bank=src>>16;
    sr=nz(nzsc(bank<<10,bank,0,bank),r[4]);
    at=ip+37;ip+=38;cost=6;
    return 32;
}
static bool turn_xy(U *r,H *mem,U &sr) {
    U base=r[5];
    if(base<=0x1010 || base>=RAM-52)return false;
    H *p=mem+base;
    U desc=pair(p+51);
    if(desc<base+53 || desc>=RAM-10)return false;
    p[25]=H(mem[desc+9]+p[23]+mem[0x100f]);
    H y=H(p[24]-mem[desc+10]+mem[0x1010]);
    r[3]=0x1010;r[4]=p[26]=H(y+240);
    sr=nzsc(sr&63,y,240,y+240);
    return true;
}

// Walk inactive or non-matching entries. The comparison on a match and
// the final return stay in the guest. Scratch words of the last multiply
// remain visible to the guest after a batch.
static unsigned lookup_rows(U *r,H *mem,U &sr,U &sb,U left) {
    const U base=r[5],sp=r[0];
    if(base<8 || base>=RAM-19 || sp+1!=base)return 0;
    H *p=mem+base;
    U desc=pair(p+17);
    if(!desc || desc>=RAM-17 || (desc<base+20 && desc+17>=base-7))return 0;
    U count=mem[desc+14],table=pair(mem+desc+16);
    if((count&0x8000) || !table || table>=RAM || p[3])return 0;
    U i=p[2],used=0,offset=0,ret=0;
    while(i<count && left-used>=123) {
        const U row=table+148*i;
        if(row+7>=RAM || (row<base+20 && row+7>=base-7))break;
        bool live=mem[row+2]&1;
        if(live && mem[row+7]==p[19])break;
        p[4]=0;p[5]=count;p[6]=i;p[7]=0;p[8]=table;p[9]=0;
        if(live) {p[10]=table;p[11]=0;}
        offset=live?7:2;ret=live?0x0303:0x02e5;
        r[1]=row+offset;used+=live?123:78;
        ++i;
    }
    if(!used)return 0;
    mem[sp]=0;mem[sp-1]=i-1;mem[sp-2]=0;mem[sp-3]=148;
    mem[sp-4]=ret;mem[sp-5]=UNSP_Z|1;mem[sp-6]=base;
    r[2]=r[4]=0;r[3]=p[2]=i;sb=count>>12;
    sr=nzsc(0,0,0,0);
    return used;
}
