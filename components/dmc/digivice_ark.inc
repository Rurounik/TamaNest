// SPDX-License-Identifier: GPL-3.0-or-later
// D-Ark list and transform preparation. Each entry is enabled only by a
// matching program span. A successful call leaves even the scratch words
// and the last instruction cost visible, as the interpreter would.

// Set up the descriptor search and the two bank walks. Stop before the
// first comparison or bit test. The guest still selects the actual slot.
__attribute__((noinline))
U ark_begin(U *r,H *mem,U &sr,U &sb,const H *code,
                   U &ip,U &at,int &cost,U left) {
    const U sp=r[0];
    if(sp<0x1020 || sp>=RAM-25)return 0;
    H *p=mem+sp;
    const bool d3=model==DV_D3;
    const U small=model==DV_25;
    const U flags=d3?0xff1:small?0x1244:0xffc;
    if(small && sp<=flags+22)return 0;
    if(ip==draw.begin[3]) {
        // 25th loads a clock and a descriptor, then raises BP for
        // the first channel. Reject the entire span on stack aliasing.
        const U ptr=p[3];
        if(sp>=RAM-6 || !ptr || p[4] || ptr+135>=sp-74)return 0;
        p[0]=H(r[5]);p[-69]=1000;
        p[-68]=mem[ptr+134];p[-67]=mem[ptr+135];
        r[2]=mem[ptr+2]&=0xfffd;
        r[0]=sp-74;r[5]=sp+3;r[3]=ptr+2;r[4]=0;
        at=ip+41;ip+=43;cost=4;sr=1;
        return 33;
    }
    if(ip==draw.begin[0]) {
        const U bit=mem[flags]&1;
        p[0]=H(r[5]);p[-2]=3-bit;p[-3]=1-bit;
        p[-5]=p[-7]=p[-8]=0;p[-6]=1;
        p[-9]=H(ip+49);p[-10]=3;
        r[0]=sp-11;r[5]=sp-7;r[3]=0;r[4]=sp-8;
        at=ip+47;ip+=100;sr=3;cost=9;
        return 39;
    }
    const bool reserve=ip==draw.begin[2];
    const U index=p[3],used=reserve?62:44;
    if(index>1 || left<used)return 0;
    const U base=(d3?0xd6f:small?0xd40:0xd7a)+!reserve;
    p[0]=H(r[5]);
    p-=reserve?22-2*small:6-small;
    if(reserve) {
        p[0]=mem[flags]>>11;
        p[1]=code[(d3?0x5f114:small?0x589ce:0x6ffa4)-BOOT+p[0]];
        p[6-small]=H(base);p[7-small]=0;
        sr=(d3 || small)?0x1403:0x1803;
    } else {
        p[3]=H(base);p[4]=0;sr&=0xfc00;
    }
    r[5]=p-mem;r[0]=r[5]-1;
    ip+=reserve?29:9;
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
bool ark_origin(U *r,H *mem,U &sr,U &ip,U &at) {
    U bp=r[5];
    if(bp<10 || bp>=RAM-34 || r[0]!=bp-1)return false;
    H *p=mem+bp;
    U slot=model==DV_25?29:33,src=p[slot];
    if(p[slot+1] || !src || src+118>=bp-8)return false;
    U dest=src+112;
    mem[dest]=H(r[1]);mem[dest+1]=H(r[2]);
    mem[dest+2]=mem[dest+3]=0;
    p[-6]=p[-2]=H(dest);p[-4]=H(dest+6);
    p[-5]=p[-3]=p[-1]=0;p[-8]=1;p[-7]=H(ip+48);
    r[0]=bp-9;r[1]=r[4]=0;r[2]=bp-1;r[3]=dest;
    sr=3;at=ip+46;ip=0x30000u|reinterpret_cast<const H *>(boot)[at+1-BOOT];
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
U ark_skip_fade(U *r,H *mem,U &sr,U &sb,U &ip,U &at) {
    if(r[5]>=RAM-5)return 0;
    H *p=mem+r[5];
    U ptr=p[4];
    if(!ptr || ptr>=RAM || p[5])return 0;
    U v=mem[ptr];
    if((v&2) && mem[reinterpret_cast<const H *>(boot)[ip-BOOT+12]]>=1024)return 0;
    r[3]=(v&2)?10:ptr;r[4]=0;
    sb=((v&1)<<3)|(sb>>1);
    sr=UNSP_Z|UNSP_C|3;
    at=ip+((v&2)?18:8);ip=0x30000u|reinterpret_cast<const H *>(boot)[ip-BOOT+9];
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
        sr=UNSP_Z|3;sb=0;at=ip+71;
    }
    if(!p[10] && left-used>=8) {
        p[10]=0xffff;r[4]=0xffff;
        sr=(sr&0xfc00)|3|UNSP_C|UNSP_Z;at=ip+73;ip+=246;
        used+=8;
    }
    return used;
}

// Three argument lists built from the same live transform. Preserve the
// low-word addition carry and the final nibble of the signed 8-bit shift.
U ark_transform_args(U *r,H *mem,U &sr,U &sb,U &ip,U &at,U left) {
    const U bp=r[5];
    const bool move=ip==draw.transform_args[0],scale=ip==draw.transform_args[1];
    if(bp<10 || bp>=RAM-34 || r[0]+(move?7:5)!=bp)return 0;
    H *p=mem+bp;
    const U slot=model==DV_25?29:33,src=p[slot];
    if(!src || src+118>=bp-8 || p[slot+1])return 0;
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
        at=ip+3;ip+=100;cost=5;
        return 4;
    }
    if(left<18)return 0;
    p[-7]=H((sr&0xfc00)|2);p[-6]=H(ip+24);
    p[-5]=p[7];p[-4]=p[8];p[-3]=p[-1]=0;p[-2]=15;
    r[0]=bp-8;r[2]=15;r[3]=0;r[4]=bp-1;
    sr=p[-7];at=ip+22;ip=ip==0x28102?0x4bdfc:ip==0x2c85d?0x471e5:0x43baf;cost=9;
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
    // The evolution overlays have separate read/modify and copy
    // passes. Both darken the live 5-bit components with integer shifts.
    const bool dim=ip==draw.bright[2] || ip==draw.bright[3];
    const bool copy=ip==draw.bright[0] || ip==draw.bright[2];
    const U bp=r[5],stride=copy?73:68,tmp=dim?(copy?12:33):(copy?17:53);
    if(bp>=RAM-tmp-3)return 0;
    H *p=mem+bp;
    const U dst=p[8],gain=p[dim?tmp-1:(copy?16:48)];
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
            auto up=[gain,dim](U c) {c&=31;return dim?c-((c*gain)>>5):c+(((31-c)*gain)>>5);};
            mem[dst+j]=H((v&0x8000)|(up(v>>10)<<10)|(up(v>>5)<<5)|up(v));
        }
        const U last=mem[dst+n-1];
        p[tmp]=v;p[tmp+1]=(last>>10)&31;p[tmp+2]=(last>>5)&31;p[tmp+3]=last&31;
        p[8]=H(dst+n);p[10]-=n;
        r[1]=last&0x3e0;r[2]=dst+n;r[3]=0;r[4]=last;
        sr=UNSP_Z|3;sb=0;at=ip+(copy?77:71);
    }
    if(!p[10] && left-used>=8) {
        p[10]=0xffff;r[4]=0xffff;sr=(sr&0xfc00)|UNSP_C|UNSP_Z|3;
        at=ip+(copy?79:73);ip=0x30000u|reinterpret_cast<const H *>(boot)[at+1-BOOT];used+=8;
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
    // D-3 and 25th clamp and double the mixer result before the
    // port write. Keep the raw product in RAM, including on clipping.
    // The branch selected for each sample determines the guest budget.
    if(model!=DV_ARK) {
        U n=0,used=0,value=0,gain=mem[0x9be];
        U &sb=cpu.m_core->m_sb;
        while(n<count) {
            H raw=H((gain*U(int16_t(mem[src+n])))>>16);
            bool high=int16_t(raw)>=0x3ffc,low=int16_t(raw)<-0x4000;
            U slots=(high?23u:low?24u:25u)-(n+1==count);
            if(slots>left-used)break;
            used+=slots;++n;
            value=high?0x7fef:low?0x8000:H(raw<<1);
            if(!high && !low)sb=((sb<<1)|(raw>>15))&15;
            mem[0x708]=raw;
            write16(0x78f9,H(value));
            mem[model==DV_D3?0xd6e:0xd36]=H(value);
        }
        if(!n)return 0;
        r[2]=src+n;r[3]=0;r[4]=value;r[5]=gain;r[14]=count-n;
        sr=(sr&0xfc00)|UNSP_C|(n==count?UNSP_Z:0);
        if(n==count){at=0x949e;ip=0x94a1;cost=4;}
        else {at=0x949f;cost=5;}
        return used;
    }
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
    sr=p[-4]=H(ip>>16);p[-3]=H(ip+129);
    at=ip+127;ip=0x20000u|reinterpret_cast<const H *>(boot)[at+1-BOOT];
    return used;
}

// Prepare the child descriptor and its optional parent transform.
// Stop at CALL so the normal transform code still sees the guest stack.
static U ark_parent(U *r,H *mem,U &sr,U &ip,U &at,U left) {
    const U bp=r[5];
    if(bp<8 || bp>=RAM-36 || r[0]+1!=bp)return 0;
    H *p=mem+bp;
    const bool compact=ip==0x1473f;
    const U slot=compact?29:33;
    const U base=p[slot];
    if(!base || p[slot+1] || base+137>=bp-6)return 0;
    const H *obj=mem+base;
    const U parent=obj[136];
    if(obj[137] || (!compact && (obj[2]&0x8000)) || (parent && !(obj[2]&0x0800)))return 0;
    const U n=(parent?72:49)-(compact?18:0);
    if(left<n || parent>0xffff-118)return 0;
    p[0]=obj[134];p[1]=obj[135];
    if(compact) {
        p[10]=H(parent);
        ip-=28; // The 25th passes time directly, with no copy of the four locals.
    } else {
        p[2]=p[12]=p[35];p[3]=p[13]=p[36];p[14]=H(parent);
    }
    r[2]=bp-1;r[4]=0;
    if(parent) {
        r[0]=bp-7;r[3]=p[-2]=H(parent+118);p[-1]=0;
        p[-4]=H(base+118);p[-3]=0;
        p[-6]=1;p[-5]=H(ip+90);at=ip+88;ip=compact?0x37bbe:ip==0x11fb7?0x3546f:0x3a58d;
    } else {
        r[0]=bp-5;r[3]=p[-2]=H(base+118);p[-1]=0;
        p[-4]=1;p[-3]=H(ip+118);at=ip+116;ip=compact?0x37b86:ip==0x11fb7?0x35437:0x3a555;
    }
    sr=3;
    return n;
}

// Append this object to its current list. Keep the entry count and
// output pointer live, even if an animation swaps lists between frames.
U ark_append(U *r,H *mem,U &sr,U &sb,U left) {
    const U bp=r[5];
    if(bp>=RAM-34)return 0;
    H *p=mem+bp;
    const U slot=model==DV_25?29:33,base=p[slot];
    if(!base || p[slot+1] || base+135>=bp)return 0;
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
        p[slot-6]=0;r[1]=0;r[2]=2*i;sr=1|UNSP_Z;sb=0;
    }
    U out=model==DV_25?2:4;
    p[out]=p[out+1]=0;r[3]=r[4]=0;
    return hidden?15:66;
}

// Pair the inverse factors before the fixed-point multiply. Preserve the
// sign extension, status word and the last four shifted bits.
bool ark_factors(U *r,H *mem,U &sr,U &sb,U ip) {
    const U bp=r[5];
    if(bp<8 || bp>=RAM-34 || r[0]+1!=bp)return false;
    H *p=mem+bp;
    const U slot=model==DV_25?29:33,base=p[slot];
    if(!base || p[slot+1] || base+137>=bp-6)return false;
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

// Both families build text in RAM as well as reading it from a bank.
// Retain the terminating test and the live pointer in the caller's frame.
bool read_label_word(U *r,U &sr,U slot,U out) {
    U bp=r[5];
    if(bp>=RAM-std::max(slot+1,out))return false;
    H *p=ram+bp;
    U src=pair(p+slot);
    if(!src || src>=0x3fffff || (src>=RAM && src<BOOT) ||
       (src>=bp+slot && src<=bp+slot+1) || H(src)==65535)return false;
    H value=read16(src);
    put_pair(p+slot,src+1);p[out]=value;
    r[1]=H(src);r[2]=src>>16;r[3]=H(src+1);r[4]=value;
    sr=nz((src>>16)<<10,value);
    return true;
}

// The 25th accumulates a 16-bit sum of a live input block. Process one
// contiguous mapping at a time. Keep the caller's final bounds check.
U sum_guest_words(U *r,U &sr,U left) {
    U bp=r[5];
    if(bp>=RAM-7 || left<16)return 0;
    H *p=ram+bp;
    U i=p[1],end=p[7],base=pair(p+5);
    if(i>=end || base>=0x400000-i)return 0;
    U addr=base+i;
    U n=std::min({end-i,left/16, BLOCK/2-(addr&(BLOCK/2-1))});
    if(addr<RAM && (addr+n>RAM || (addr<=bp+1 && addr+n>bp)))return 0;
    const H *v=addr<RAM?ram+addr:rom_run(addr,n);
    if(!v || !n)return 0;
    U sum=p[0];
    for(U j=0;j<n;j++)sum+=v[j];
    addr+=n-1;
    p[0]=H(sum);r[3]=H(addr);r[4]=p[1]=H(i+n);
    sr=nzsc((addr>>16)<<10,i+n-1,1,i+n);
    return 16*n;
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
    if(!ptr)return 0;
    if(ptr<RAM) {
        if(model==DV_ARK)return 0;
        n=std::min(n,RAM-ptr);
        if(ptr<=bp+slot+1 && ptr+n>bp)return 0;
    }
    const H *src=ptr<RAM?mem+ptr:rom_run(ptr,n);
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
U ark_root_step(U *r,H *mem,U &sr,U &sb,unsigned left,U start) const {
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
    p[-6]=H(flags);p[-5]=H(start+11);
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
    const H *op=reinterpret_cast<const H *>(boot)+(ip-BOOT);
    const U index=op[12],limit=op[15];
    if(base<=index || base>=RAM-22)return 0;
    H *p=mem+base;
    H n=H(p[4]-1);
    if(n&0x8000) {
        r[4]=p[4]=n;sr=nzsc(sr,n,65535,n+65536u);
        at=ip+6;ip=0x20000u|op[7];cost=5;return 7;
    }
    if(mem[index]>limit) {
        U i=mem[index];
        r[4]=i;p[4]=n;p[20]=0;sr=nzsc(sr&63,i,65535-limit,i+65536-limit);
        at=ip+17;ip=0x20000u|op[7];cost=5;return 14;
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
bool turn_xy(U *r,H *mem,U &sr) {
    U base=r[5];
    const U yaddr=model==DV_D3?0x1005:model==DV_25?0x1258:0x1010;
    if(base<=yaddr || base>=RAM-52)return false;
    H *p=mem+base;
    U desc=pair(p+51);
    if(desc<base+53 || desc>=RAM-10)return false;
    p[25]=H(mem[desc+9]+p[23]+mem[yaddr-1]);
    H y=H(p[24]-mem[desc+10]+mem[yaddr]);
    r[3]=yaddr;r[4]=p[26]=H(y+240);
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

// A second display pass in D-3 and 25th uses a shorter actor record.
// Evaluate the live multipliers and clamp both channels before entering
// the descriptor builder. Retain every intermediate field on the stack.
static U object_opacity(U *r,H *mem,U &sr,U &sb) {
    U bp=r[5];
    if(bp<6 || bp>=RAM-55 || r[0]+1!=bp)return 0;
    H *p=mem+bp;
    U obj=p[54];
    if(!obj || p[55] || obj+114>=bp-5)return 0;
    H *v=mem+obj;
    p[9]=p[35]=H(r[1]);p[10]=p[36]=H(r[2]);
    U prod=v[113]*U(v[6]);
    H x=H(prod)>>8,y=H(int16_t(v[114])>>3);
    U slots=76;
    p[37]=x;p[38]=64;p[39]=std::min<H>(x,64);slots+=x>64;
    if(y&0x8000){p[42]=0;slots-=7;}
    else{p[40]=y;p[41]=32;p[42]=std::min<H>(y,32);slots+=y>32;}
    p[11]=p[39];p[12]=p[42];r[2]=p[-4]=H(bp+13);
    p[-3]=p[-1]=0;p[-2]=v[8];
    r[3]=0;r[4]=bp-1;r[0]=bp-5;sr=0;
    sb=((v[114]&7)<<1)|((prod>>7)&1);
    return slots;
}

// Pack both coordinates, flip bits, layer and palette. Yield at the
// scale call so variations of its implementation are handled normally.
static U object_descriptor(U *r,H *mem,U &sr,U &sb) {
    U bp=r[5];
    const U sp=r[0];
    if(bp<8 || bp>=RAM-55 || (sp+1!=bp && sp+5!=bp))return 0;
    H *p=mem+bp;
    U obj=p[54];
    if(!obj || p[55] || obj+112>=bp-7)return 0;
    H *v=mem+obj;
    U flags=v[4],layer=v[5],extra=(flags&0x600)==0x600;
    p[43]=(v[2]&256)?0:p[12];p[44]=extra?v[107]:0;
    p[24]=H((p[24]&0xfc0)|((flags&0x180)<<7)|((v[1]>>14)<<12)|(p[9]>>10));
    p[25]=H((layer&255)|((layer>>9)<<8));
    p[26]=H((p[26]&0xf000)|((flags&2)<<10)|((flags&4)<<8)|((flags&0x2000)>>4)|
            ((p[11]&127)<<2)|((flags>>11)&3));
    p[27]=H((p[44]<<8)|((p[43]&63)<<2)|((flags>>9)&3));
    p[22]=v[110];p[23]=v[112];
    r[2]=mem[sp-1]=p[7];r[3]=mem[sp]=p[8];r[4]=sp;r[1]=v[1];r[0]=sp-2;
    sb=v[112]>>12;sr=0;
    return 231+6*extra-((v[2]>>8)&1);
}
