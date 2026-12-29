// SPDX-License-Identifier: GPL-3.0-or-later
// D-Ark display descriptors. Never infer a menu from the buttons or skip
// the ROM's display logic. Each span below ends before the next CALL or
// executes a complete leaf, including its return, flags and scratch words.
__attribute__((noinline))
unsigned selector_entry(U *r,U &sr,U &sb,U &ip,U &at,int &cost,U left) {
    const U sp=r[0];
    if(sp<42 || sp>=RAM-6 || left<12)return 0;
    H *p=ram+sp;
    const U ptr=p[3];
    if(ip==0x11395 && sp>=90 && !p[4] && ptr &&
       ptr+135<sp-78 && !(ram[ptr+2]&0x8000) && left>=55) {
        // Prepare the six animation channels using the current frame
        // time. Parent-relative time still goes through the original path.
        H *base=p-73;
        *p=H(r[5]);base[0]=1000;
        base[1]=ram[ptr+134];base[2]=ram[ptr+135];
        base[32]=base[3]=p[5];base[33]=base[4]=p[6];
        r[2]=ram[ptr+2]&=0xfffd;
        r[0]=sp-78;r[5]=sp+3;r[3]=ptr+2;r[4]=0;
        at=0x113e0;ip=0x113e2;cost=4;sr=0;
        return 55;
    }
    if(ip==0x280f0) {
        // Begin one descriptor. Keep the flag test in a separate call.
        *p=H(r[5]);p[-4]=p[5];p[-6]=H(sp-4);p[-5]=0;
        r[5]=r[2]=sp-4;r[3]=0;r[4]=sp-5;r[0]=sp-7;
        sr&=0xfc00;at=ip+13;ip+=14;cost=6;
        return 11;
    }
    if(ip==0x28291 && !p[4] && ptr && ptr<RAM-12 &&
       (ptr+12<sp-38 || ptr>sp) && !(ram[ptr+11]&63) && left>=38) {
        // Sprite mode selects one of two uploads. Both have three args.
        const U mode=(ram[ptr+11]>>6)&63;
        const bool alternate=mode!=32;
        const U value=alternate?0x3cc:ram[ptr+12]&255;
        *p=H(r[5]);p[-38]=H(ptr);p[-37]=0;p[-36]=H(value);
        r[5]=sp-35;r[0]=sp-39;r[2]=ptr;r[3]=value;r[4]=sp-36;
        sr=0;sb=(ram[ptr+11]>>2)&15;cost=6;
        ip=alternate?0x282b5:0x282cc;at=ip-1;
        return alternate?32:38;
    }
    if(ip==0x4b8f8 && !p[4] && ptr && ptr<RAM && ptr!=sp && left>=13 && !(ram[ptr]&(model==DV_25?0x8000:0x2000))) {
        *p=H(r[5]);r[1]=r[4]=0;r[3]=ptr;r[0]=sp+2;
        sr=p[1];at=ip+35;ip=((sr&63)<<16)|p[2];cost=10;
        return 13;
    }
    if(ip==0x289ea && left>=42 && p[4]==1 && ptr<0x28f) {
        // Unity scale takes the central branch, with no interpolation.
        *p=H(r[5]);p[-9]=p[-7]=H(ptr);p[-8]=p[-6]=1;
        r[1]=r[3]=r[4]=p[-10]=p[-3]=p[-1]=32;p[-2]=63;
        r[0]=sp+2;sr=p[1];at=ip+95;ip=((sr&63)<<16)|p[2];cost=10;
        return 42;
    }
    return 0;
}

__attribute__((noinline))
unsigned selector_fields(U *r,U &sr,U &sb,U &ip,U &at,int &cost,U left) {
    const U bp=r[5];
    if(bp<10 || bp>=RAM-29 || left<25)return 0;
    H *p=ram+bp;
    const U a=p[0];
    if(!a || p[1] || a+28>=bp-8)return 0;
    const H *v=ram+a;
    if(ip==0x1d629 && left>=42) {
        // Add velocity once per axis. The following acceleration step
        // sees the exact carry and scratch registers of the second add.
        for(U off:{0u,2u}) {
            U sum=v[off]+v[off+4];
            ram[a+off]=H(sum);
            ram[a+off+1]=H(v[off+1]+v[off+5]+(sum>>16));
        }
        r[1]=0;r[2]=a+3;r[3]=v[2];r[4]=v[3];
        at=0x1d652;ip=0x1d653;cost=6;sr=UNSP_Z;
        return 42;
    }
    if(ip==0x1d7e8 && r[0]==bp-1 && left>=34 && v[25]) {
        p[2]=v[26];p[3]=v[27];
        p[-4]=H(bp+4);p[-3]=0;p[-2]=v[22];p[-1]=1;
        r[0]=bp-5;r[2]=bp+4;r[3]=1;r[4]=bp-1;
        sr=0;at=0x1d80f;ip=0x1d810;cost=6;
        return 34;
    }
    if(ip==0x1d812 && r[0]==bp-5) {
        p[-1]=r[2]=v[21]&0x8000?0xffff:0; p[-3]=r[1]=v[20]&0x8000?0xffff:0;
        p[-2]=v[21];p[-4]=v[20];
        r[3]=v[21];r[4]=v[20];
        sb=v[21]>>12;sr=nz(0,r[2]);
        at=0x1d82a;ip=0x1d82b;cost=6;
        return 25;
    }
    if(ip==0x1d82e && r[0]==bp-1 && left>=39 && !r[3] && !r[4] &&
       r[1]<65536 && r[2]<128) {
        const U value=(r[1]>>8)|(r[2]<<8);
        const U level=std::min<U>(value,256u);
        p[19]=p[21]=value;p[22]=256;p[23]=level;p[24]=level>>2;
        p[17]=H((p[17]&0xfe03)|((level>>2)<<2));
        p[-2]=v[16];p[-1]=v[17];
        r[2]=v[16];r[3]=v[17];r[4]=bp-1;r[0]=bp-3;
        sb=(r[1]>>4)&12;sr=0;
        at=0x1d85c;ip=0x1d85d;cost=6;
        return 38+(value>256);
    }
    if(ip==0x1d85f && r[0]==bp-3 && left>=125) {
        const U other=p[2];
        if(!other || p[3] || other+3>=bp-8)return 0;
        const H *attr=ram+other;
        // Three packed words combine the palette, scale and tile flags.
        // The temporary coordinates are visible later in the same pass.
        p[13]=v[1];p[14]=v[3];
        p[15]=H((p[15]&0xc000)|((r[1]&63)<<6)|(v[12]>>10)|
                ((attr[1]>>14)<<12));
        p[16]=H((v[23]&255)|((v[23]>>9)<<8));
        p[17]=H((p[17]&0xf3ff)|(((attr[3]&64)<<4)|((attr[3]&32)<<6)));
        p[-2]=H(bp+4);p[-1]=0;
        r[1]=attr[1];r[2]=bp+4;r[3]=0;r[4]=bp-1;
        sb=(attr[3]>>1)&15;sr=0;
        at=0x1d8e4;ip=0x1d8e5;cost=6;
        return 125;
    }
    return 0;
}

// Pack a pair of signed fixed-point interpolation operands. Keep the
// multiply/shift and divide calls live so audio interrupts and the CPU
// slice limit can still intervene at the same instructions.
__attribute__((noinline))
unsigned keyframe(U *r,U &sr,U &sb,U &ip,U &at,int &cost,U left) {
    const bool first=ip==0x3158f;
    U base=first?r[0]-16:r[5];
    if(base<12 || base>=RAM-22 || (!first && r[0]+6!=base) || left<37)return 0;
    H *p=ram+base;
    U ptr=p[19];
    if(!ptr || p[20] || ptr+14>=base-9)return 0;
    const H *v=ram+ptr;
    const U low=(first?p[21]:v[13])+(v[11]^65535)+1;
    const U high=(first?p[22]:v[14])+(v[12]^65535)+(low>>16);
    const H sign=high&0x8000?65535:0;
    if(first) {
        p[16]=H(r[5]);p[0]=p[1]=0;
        p[12]=p[-5]=H(low);p[-4]=H(high);p[-3]=p[-2]=sign;p[-1]=16;
        r[0]=base-6;r[3]=16;r[5]=base;
    } else {
        for(U j=0;j<4;++j)p[12+j]=p[int(j)-8]=H(r[1+j]);
        p[-1]=p[-2]=sign;p[-3]=H(high);p[-4]=H(low);
        r[0]=base-9;r[3]=H(high);
    }
    r[1]=r[2]=sign;r[4]=p[12];sb=(high>>12)&15;
    sr=nz(nzsc(0,first?p[22]:v[14],v[12]^65535,high),r[4]);
    ip=first?0x315ad:0x315d4;at=ip-1;cost=6;
    return first?29:37;
}

// The two keyframe widths share the same final accumulation. The
// previous and current key, caller stack and output object must be disjoint.
__attribute__((noinline))
unsigned finish_channel(U *r,U &sr,U &sb,U &ip,U &at,int &cost,U left) {
    const U base=r[5];
    const bool wide=ip==0x31d6f;
    const U locals=wide?8:6;
    if(left<34 || base<6 || base>=RAM-14 || r[0]+5!=base)return 0;
    H *p=ram+base,*s=p+locals;
    U ptr=s[3];
    if(!ptr || s[4] || ptr+18>=base-5)return 0;
    H *v=ram+ptr;
    p[2]=H(r[1]);p[3]=H(r[2]);
    U lo=p[0]+p[2],hi=p[1]+p[3]+(lo>>16);
    if(wide) {
        v[15]=r[1]=H(lo);v[16]=r[2]=H(hi);
        v[17]=s[5];v[18]=s[6];r[3]=0;r[4]=ptr+16;
        at=0x31d8e;
    } else {
        v[1]=r[1]=H((H(lo)>>8)|(hi<<8));r[2]=s[6];
        v[13]=s[5];v[14]=s[6];r[3]=ptr+1;r[4]=0;
        sb=(lo>>4)&15;at=0xff6a;
    }
    r[5]=s[0];r[0]=base+locals+2;
    sr=s[1];ip=((sr&63)<<16)|s[2];cost=10;
    return wide?32:34;
}

// Start the variable-width and fixed-width channels at the same key
// times. An equal pair or a record outside RAM uses the full interpreter.
__attribute__((noinline))
unsigned start_channel(U *r,U &sr,U &sb,U &ip,U &at,int &cost,U left) {
    const bool wide=ip==0x31d04;
    const U sp=r[0],base=sp-(wide?8:6);
    if(sp<20 || sp>=RAM-6 || left<75)return 0;
    H *p=ram+base;
    const H *args=ram+sp;
    const U ptr=args[3];
    if(!ptr || args[4] || ptr+18>=base-5)return 0;
    const H *v=ram+ptr;
    if(!(v[0]&0xff00))return 0;
    unsigned used=wide?66:62;
    if(wide) {
        if((v[8]==v[10] && v[7]==v[9]) || (v[12]==v[14] && v[11]==v[13]))return 0;
        used+=4*(v[8]==v[10])+4*(v[12]==v[14]);
        p[4]=v[7];p[5]=v[9];p[6]=v[11];p[7]=v[13];
    } else {
        if(v[7]==v[8] || (v[10]==v[12] && v[9]==v[11]))return 0;
        used+=4*(v[10]==v[12]);
        p[4]=v[9];p[5]=v[11];
    }
    ram[sp]=H(r[5]);p[0]=p[1]=p[2]=p[3]=0;
    p[-4]=H(ptr);p[-3]=0;p[-2]=args[5];p[-1]=args[6];
    r[5]=base;r[0]=base-5;r[2]=args[5];r[3]=args[6];r[4]=base-1;
    sb=(v[0]>>4)&15;sr=0;cost=6;
    ip=wide?0x31d5b:0xff35;at=ip-1;
    return used;
}

// A moving channel breaks the constant-channel run. On return the ROM
// prepares the next channel in one of two stack layouts. Stop before
// the next call, leaving the requested channel and its time on the stack.
__attribute__((noinline))
unsigned next_channel(U *r,U &sr,U &sb,U &ip,U &at,int &cost,U left) {
    (void)sb;
    const U sp=r[0],bp=r[5];
    if(sp>=RAM-84 || sp+5!=bp || left<14)return 0;
    H *p=ram+bp;
    const bool first=ip<0x12000;
    const H *args=p+(ip==draw.countdown?72:first?76:33);
    const U ptr=args[0];
    if(!ptr || args[1] || ptr+112>=sp)return 0;
    if(ip==0x1145b || ip==draw.countdown) {
        // Frame countdown. Zero and the permanent marker have distinct
        // paths. Do not consume another guest tick on a short slice.
        if(left<47)return 0;
        H &timer=ram[ptr+8];
        const bool active=timer && timer!=0x7fff;
        const unsigned used=active?46:timer?31:21;
        if(active){--timer;r[2]=ptr+8;}
        r[0]=sp+4;r[3]=ptr+8;r[4]=timer;
        sr=nzsc(0,timer,65535,timer+65536u);
        at=ip+54;ip+=timer?55:57;cost=timer?2:4;
        return used;
    }
    U offset;
    switch(ip) {
        case 0x113f4: case 0x1204a: offset=33;break;
        case 0x11408: case 0x1205a: offset=52;break;
        case 0x1141c: case 0x1206a: offset=67;break;
        case 0x11431: case 0x1207b: offset=82;break;
        case 0x11446: case 0x1208c: offset=97;break;
        default:return 0;
    }
    const U index=first?3:2;
    ram[sp+1]=H(ptr+offset);ram[sp+2]=0;
    ram[sp+3]=r[2]=p[index];ram[sp+4]=r[3]=p[index+1];r[4]=sp+4;
    sr&=0xfc00;
    ip+=(first?18:14)+(offset>=67);at=ip-1;cost=6;
    return first?14:12;
}
