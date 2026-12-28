// SPDX-License-Identifier: GPL-3.0-or-later
// Common layout. One verified basic block per entry, ending at or before a
// guest call, spin or return. No lookahead beyond the available slots.
// Called only for a full PC registered by DrawOps::setup on this ROM.
__attribute__((noinline))
unsigned ark_hot(U *r,U &sr,U &sb,U &ip,U &at,int &cost,U left) {
    const U sp=r[0],bp=r[5];
    const U display=model==DV_D3?0xff1:0xffc;
    const U table_base=model==DV_D3?0x12ea:model==DV_25?0x1540:0x12f6;
    auto stop=[&](U next,U slots,int cycles=6) {
        at=next-1;ip=next;cost=cycles;return slots;
    };
    auto ret=[&](U last,U top,U slots) {
        r[0]=top;sr=ram[top-1];ip=((sr&63)<<16)|ram[top];
        at=last;cost=(last==0x60a8c?8:10);return slots;
    };
    switch(ip) {
    // The virtual LCD has two ordinary command latches. Preserve the
    // status check and let the original busy and panel-ID paths run.
    case 0x490f3:case 0x4910f:
        if(left<20 || !sp || sp>=RAM-3 || (reg(0x705a)&0xf0))return 0;
        ram[sp]=H(bp);
        reg(0x705b)=ram[sp+3];r[2]=reg(0x7050)=model==DV_25?(ip==0x490f3?0xa0bf:0xa0af):
            (ip==0x490f3?0xa083:0xa0a3);
        r[3]=0x7050;r[4]=0;
        return ret(ip+27,sp+2,20);
    case 0x4914b: {
        if(left<18 || sp<3 || sp>=RAM-3 || (reg(0x705a)&0xf0))return 0;
        U x=ram[sp+3],v=x+0xa0b0;
        ram[sp]=H(bp);ram[sp-2]=0;r[0]=sp-3;r[5]=sp-2;
        r[2]=reg(0x7050)=H(v);r[3]=0x7050;r[4]=0;
        sr=nz(nzsc(0,x,0xa0af,v),0);
        return stop(0x49164,18);
    }
    // Four-word display-list entry. Exclude all aliases with locals.
    case 0x39653:case 0x39698: {
        bool first=ip==0x39653;
        U n=first?9:5;
        if(left<n || bp<3 || bp>=RAM-17 || sp!=bp-1)return 0;
        H *p=ram+bp;
        if(first){p[8]=H(display);p[9]=0;}
        p[first?10:17]=p[4];r[3]=p[-2]=16;r[4]=p[-1]=p[1];
        r[0]=bp-3;sr=nz(sr,r[4]);
        return stop(first?0x3965d:0x3969d,n,8);
    }
    case 0x3965f: {
        if(left<156 || bp<0x1003 || bp>=RAM-19 || sp!=bp-3)return 0;
        H *p=ram+bp;
        if(p[8]!=display || p[9] || p[3] || r[1]>65535)return 0;
        U index=p[10]*r[1],dst=p[2]+1+4*index;
        if(index>=0x4000 || dst+3>=sp)return 0;
        p[11]=H(dst);p[12]=0;p[13]=4;p[14]=p[15]=p[16]=0;
        for(U j=0;j<4;j++)p[19]=ram[dst+j]=ram[display+j];
        r[0]=bp-1;r[1]=4;r[2]=r[3]=r[4]=sb=0;sr=UNSP_Z|UNSP_C;
        return stop(0x39698,156,2);
    }
    case 0x3969f: {
        if(bp<3 || bp>=RAM-25 || sp!=bp-3)return 0;
        H *p=ram+bp;
        U n=p[25]?13:14;
        if(left<n)return 0;
        r[3]=p[5]=H(p[17]*r[1]);r[1]=r[4]=p[18]=H(r[3]|(p[25]?0x300:0x100));
        r[5]=p[22];return ret(0x396b0,bp+24,n);
    }
    // Unpack descriptor fields and build the next call's arguments.
    case 0x125bb:case 0x125cc:case 0x125f6: {
        if(bp<5 || bp>=RAM-51)return 0;
        H *p=ram+bp;
        if(ip==0x125bb) {
            if(sp!=bp-3 || left<13)return 0;
            r[0]=bp-5;p[10]=H(r[1]);p[11]=H(r[2]);p[-4]=p[8];p[-3]=p[9];
            r[2]=p[-2]=p[4];r[3]=p[-1]=p[5];r[4]=bp-1;sr&=0xfc00;
            return stop(0x125ca,13);
        }
        const U arg=model==DV_ARK?50:49;
        U ptr=p[arg];
        if(sp!=bp-5 || !ptr || ptr+3>=sp || p[arg+1])return 0;
        const H *v=ram+ptr;
        U flags=v[2];
        if(ip==0x125cc) {
            U n=(flags&256)?28:34;
            if(left<n)return 0;
            p[12]=H(r[1]);p[13]=H(r[2]);p[arg-18]=(flags&256)?0:v[3];
            r[2]=p[-4]=H(bp+14);p[-3]=0;p[-2]=p[arg-18];r[3]=p[-1]=1;r[4]=bp-1;
            sr=0;sb=(flags>>4)&15;
            return stop(0x125f4,n);
        }
        if(left<59)return 0;
        r[0]=bp-3;p[23]=p[2];p[24]=p[3];
        p[25]=H((p[25]&0xcfff)|((v[1]>>14)<<12));
        p[27]=H((p[27]&~3)|((flags>>4)&3));
        r[1]=v[1];r[2]=p[-2]=p[10];r[3]=p[-1]=p[11];r[4]=bp-1;
        sb=flags&14;sr=0;return stop(0x12633,59);
    }
    // Fixed-point division. Keep each call separate so the existing
    // normalisation and division loops retain their interrupt boundaries.
    case 0x5fe21: {
        if(sp<7 || sp>=RAM-10)return 0;
        H *p=ram+sp-2;
        U t=1;
        while(t<=4 && !p[13-t])++t;
        if(t>4 || left<8+3*t)return 0;
        p[2]=H(bp);r[5]=sp-2;r[0]=sp-7;
        for(int j=0;j<4;j++)r[j+1]=p[j-4]=p[5+j];
        sr=nz((sr&0xfc00)|UNSP_C|((p[13-t]&0x8000)>>8),p[5]);
        return stop(0x5fe40,8+3*t,12);
    }
    case 0x5fe42:case 0x5fe4a:case 0x5fb5a: {
        if(bp<9 || bp>=RAM-13)return 0;
        H *p=ram+bp;
        U src=9,n=6,top=bp-5,next=0x5fe48;
        if(ip==0x5fe42) {
            if(sp!=bp-5 || left<n)return 0;
            p[1]=H(r[1]);sr=nz(sr,p[src]);
        } else {
            bool wide=ip==0x5fe4a;
            U a=wide?p[1]:r[4],b=wide?r[1]:r[3];
            n=wide?19:9;
            if(sp!=bp-(wide?9:1) || left<n || (wide && !a) || b<=a || b>64)return 0;
            if(wide)p[0]=H(b);
            else src++;
            p[-1]=H(b-a);top=bp-2;next=wide?0x5feca:0x5fb66;
            sr=nz((sr&0xfc00)|UNSP_C,p[src]);
        }
        for(int j=0;j<4;j++)r[j+1]=ram[top-3+j]=p[src+j];
        r[0]=top-4;return stop(next,n,12);
    }
    case 0x5fecc:case 0x5fb68: {
        if(bp<10 || bp>=RAM-9 || sp!=bp-6 || left<11)return 0;
        H *p=ram+bp;
        for(int j=0;j<4;j++) {
            p[j-5]=H(r[j+1]);p[j-9]=p[j+(ip==0x5fecc?5:6)];r[j+1]=0;
        }
        r[0]=bp-10;sr=(sr&0xfc00)|UNSP_Z;
        return stop(ip+11,11,2);
    }
    case 0x60a2f:
        if(sp<5 || sp>=RAM || left<7)return 0;
        ram[sp]=H(bp);r[5]=sp-4;r[0]=sp-5;
        for(U j=0;j<4;j++)ram[sp-4+j]=H(r[4-j]);
        sr&=0xfc00;return stop(0x60a37,7);
    case 0x60a86: {
        if(!bp || bp>=RAM-6 || sp!=bp-1 || left<7)return 0;
        const H *p=ram+bp;
        for(U j=0;j<4;j++)r[4-j]=p[j];
        r[5]=p[4];return ret(0x60a8c,bp+6,7);
    }
    // Keyframe header and optional fields. Advance both live cursors.
    // Fetch through the original cartridge mapping, including dirty pages.
    case 0x114f0:case 0x11574: {
        if(bp<2 || bp>=RAM-77 || sp!=bp-1)return 0;
        H *p=ram+bp;
        U obj=p[76];
        if(!obj || p[77] || obj+143>=sp)return 0;
        H *src=ram+obj;
        U pos=pair(src+12);
        if(ip==0x114f0) {
            U base=pair(src+142);
            if(left<63 || base>=0x3ffffe || pos>=0x3ffffe - base)return 0;
            U addr=base+1+pos;
            if(addr<BOOT)return 0;
            put_pair(p+71,pos);put_pair(src+12,pos+1);
            put_pair(p+5,addr+1);
            for(U i=7;i<14;i++)p[i]=0;
            r[1]=H(addr);r[2]=addr>>16;r[3]=H(addr+1);r[4]=p[14]=read16(addr);
            sr=nz(r[2]<<10,r[4]);
            return stop(0x11535,63);
        }
        U addr=pair(p+5),flags=p[14],mask=flags&0xee00;
        U count=__builtin_popcount(mask),slots=24+28*count;
        if(left<slots || !count || addr<BOOT || addr>=0x400000-count)return 0;
        for(U i=0;i<6;i++)if(mask&((i<3?0x8000:0x4000)>>i))
            p[8+i]=read16(addr++);
        put_pair(p+5,addr);put_pair(src+12,pos+count);
        r[1]=0;r[2]=H(pos+count);r[3]=(pos+count)>>16;
        r[4]=mask&0x200?obj+13:0;
        sr=UNSP_Z|((mask&0x200)?0:UNSP_C);
        at=ip+(mask&0x200?215:184);ip=0x1164c;cost=(mask&0x200)?6:4;
        return slots;
    }
    // Update the parent transform, then return to the original multiply.
    // Only the ordinary non-negative scale path is shared.
    case 0x12236:case 0x1228d: {
        bool x=ip==0x12236;
        if(bp<8 || bp>=RAM-34 || sp!=bp-(x?7:1))return 0;
        H *p=ram+bp;
        U obj=p[33];
        if(!obj || p[34] || obj+137>=bp-8)return 0;
        H *v=ram+obj;
        U parent=v[136];
        if(v[137])return 0;
        if(parent) {
            if(!x || parent+116>=bp-8 || !(v[2]&512) || left<54)return 0;
            U a=v[83],b=ram[parent+116];
            if((a|b)&0x8000)return 0;
            p[16]=H(parent);p[-1]=p[-3]=0;
            r[4]=p[-2]=H(b);r[3]=p[-4]=H(a);
            r[1]=r[2]=0;r[0]=bp-5;sr=UNSP_Z;sb=b>>12;
            return stop(0x12270,54);
        }
        if(left<26)return 0;
        p[x?16:17]=0;r[0]=bp-1;r[2]=v[x?83:98];r[3]=obj+(x?116:117);
        r[4]=0;
        v[x?116:117]=H(r[2]);
        sr=UNSP_Z;
        return stop(x?0x1228d:0x122ee,26);
    }
    case 0x122ee: {
        if(left<66 || bp<2 || bp>=RAM-34 || sp!=bp-1)return 0;
        H *p=ram+bp;
        U obj=p[33];
        if(!obj || p[34] || obj+135>=sp || (ram[obj+2]&64))return 0;
        U list=ram[obj+134];
        if(!list || list+19>=sp || ram[obj+135] ||
           (list<=obj+135 && list+19>=obj))return 0;
        U count=ram[list+15],base=ram[list+18],dst=base+2*count;
        if(!base || ram[list+19] || dst+1>=sp)return 0;
        ram[list+15]=H(count+1);ram[dst]=H(obj);ram[dst+1]=0;
        p[27]=p[4]=p[5]=0;r[1]=r[4]=sb=0;
        r[2]=2*count;r[3]=0;sr=UNSP_Z;
        return stop(0x12334,66);
    }
    // The same pair of arguments is used for both child callbacks.
    case 0x12413:case 0x12422: {
        bool first=ip==0x12413;
        if(bp<6 || bp>=RAM-13 || sp!=bp-(first?1:5) || left<(first?11:10))return 0;
        H *p=ram+bp;
        p[-4]=p[12];p[-3]=p[13];r[2]=p[-2]=p[0];r[3]=p[-1]=p[1];
        r[4]=bp-1;r[0]=bp-5;sr&=0xfc00;
        return stop(0x12420+(first?0:14),first?11:10);
    }
    case 0x12431: {
        if(bp<4 || bp>=RAM-13 || sp!=bp-1)return 0;
        H *p=ram+bp;
        U obj=p[12];
        if(!obj || p[13] || obj+141>=bp-3)return 0;
        const H *v=ram+obj;
        U a=v[136],b=v[138],next=v[140];
        if(v[137] || v[139] || v[141] ||
           (a && (a+2>=bp-3 || (ram[a+2]&0x2000))))return 0;
        U slots=(a?16:0)+(b?37:next?44:45);
        if(left<slots)return 0;
        p[2]=H(a);p[3]=H(b);
        if(b) {
            r[0]=bp-3;r[2]=p[-2]=H(b);r[3]=p[-1]=0;r[4]=bp-1;sr=0;
            return stop(0x12496,slots);
        }
        r[2]=p[4]=p[12]=H(next);r[3]=obj+141;r[4]=next;
        if(!next) {
            r[5]=p[9];return ret(0x124ae,bp+11,slots);
        }
        sr=UNSP_C;at=0x124a8;ip=0x12413;cost=5;return slots;
    }
    // Animation duration in fixed point. The actual shift and division
    // still execute through their original instruction boundaries.
    case 0x123fc: {
        if(bp<9 || bp>=RAM-8 || sp!=bp-6 || left<18)return 0;
        H *p=ram+bp;
        for(int j=0;j<4;j++)p[5+j]=p[j-8]=H(r[j+1]);
        p[-4]=20;p[-3]=p[-2]=p[-1]=0;
        r[0]=bp-9;r[1]=20;r[2]=r[3]=0;r[4]=p[5];
        sr=nz(sr&0xfc00,p[5]);return stop(0x1240e,18);
    }
    case 0x124af: {
        if(sp<48 || sp>=RAM-4 || left<81)return 0;
        H *p=ram+sp-47;
        U obj=p[50];
        if(!obj || p[51] || obj+135>=sp-47)return 0;
        const H *v=ram+obj;
        if(v[3]==0xffff || (v[2]&0x180)!=128 || v[135])return 0;
        U parent=v[134];
        if(!parent || parent+8>=sp-47 || ram[parent+7] || ram[parent+8])return 0;
        p[47]=H(bp);p[0]=H(parent);p[1]=0;p[2]=v[113];p[3]=v[115];
        // Stop before the existing native vector-length operation.
        r[2]=parent;r[3]=r[4]=sb=0;r[0]=sp-48;r[5]=sp-47;
        sr=UNSP_Z|UNSP_C;at=0x12531;ip=0x12542;cost=4;
        return 81;
    }
    // Obtain the two table offsets for the current effect. Table words
    // in RAM may be changed between calls. Do not cache field values.
    case 0x25a2f: {
        if(sp<17 || sp>=RAM-3 || left<9)return 0;
        H *p=ram+sp-14;
        p[14]=H(bp);r[0]=sp-17;r[5]=sp-14;r[2]=p[-2]=H(sp+3);
        r[3]=p[-1]=0;r[4]=sp-15;sr&=0xfc00;
        return stop(0x25a3b,9);
    }
    case 0x25a3d:case 0x25a51:case 0x25a73: {
        if(bp<6 || bp>=RAM-17)return 0;
        H *p=ram+bp;
        if(ip==0x25a3d) {
            if(sp!=bp-3 || left<17)return 0;
            p[0]=H(r[1]);p[5]=p[8]=0;p[6]=p[17];p[7]=H(table_base);
            sr=(sr&0xfc00)|UNSP_Z;r[0]=bp-5;
        } else {
            bool first=ip==0x25a51;
            if(sp!=bp-5 || left<(first?30:26))return 0;
            U table=pair(p+(first?7:11)),idx=r[1]+(r[2]<<16);
            U addr=idx+table+(first?8:10);
            if(!addr || addr>=bp-2)return 0;
            U offset=p[first?6:10];
            if(p[first?5:9])return 0;
            U src=pair(ram+addr)+offset;
            if(src<BOOT || src>=0x3fffff)return 0;
            U value=read16(src);
            if(!first) {
                put_pair(p+1,src+1);r[0]=bp-1;r[1]=H(src);r[2]=src>>16;r[3]=H(src+1);
                r[4]=p[3]=H(value);sr=nz(r[2]<<10,value);
                return stop(0x25a8f,26);
            }
            r[1]=offset;r[2]=0;p[9]=p[12]=0;p[10]=H(value);p[11]=H(table_base);
            sr=((src>>16)<<10)|UNSP_Z;
        }
        p[-1]=p[-3]=0;p[-2]=p[0];r[3]=p[-4]=40;r[4]=0;
        return ip==0x25a3d?stop(0x25a4f,17,8):stop(0x25a71,30,8);
    }
    case 0x25b3c: {
        if(bp<2 || bp>=RAM-19 || sp!=bp-1)return 0;
        H *p=ram+bp;
        U flags=p[3],src=pair(p+1),dst=p[18];
        if((flags&0xf800)!=0x1000 || p[19] || !dst || dst>=RAM-10 ||
           (dst<=bp+19 && dst+10>=bp) || src<BOOT || src>=0x3ffff5)return 0;
        U slots=139+9*__builtin_popcount(flags&0x5f9);
        if(left<slots)return 0;
        p[4]=p[13]=1;
        ram[dst+1]=read16(src++);ram[dst+2]=read16(src++);
        static constexpr H bits[]={1,8,16,32,64,128,256,1024};
        for(U j=0;j<8;j++)
            ram[dst+3+j]=(flags&bits[j])?read16(src++):j==2?4096:j==3?64:0;
        put_pair(p+1,src);ram[dst]=0;r[1]=1;r[2]=r[4]=0;r[3]=dst;r[5]=p[14];
        return ret(0x261ff,bp+16,slots);
    }
    // Decode sprite geometry. Do not touch the layer or palette state.
    case 0x285b1: {
        if(bp<6 || bp>=RAM-53 || sp!=bp-4)return 0;
        H *p=ram+bp;
        U obj=p[51],src=r[1]+(r[2]<<16);
        if(!obj || p[52] || obj>=RAM-13 || (obj<=bp+36 && obj+13>=bp-4) ||
           src<BOOT || src>=0x3ffffd)return 0;
        const H *v=ram+obj;
        U sheet=pair(v),angle=(v[11]>>6)&63,flips=v[13]&3;
        if(sheet<BOOT || sheet>=0x3fffff || angle>=32 || p[53]>=32768)return 0;
        U slots=116+__builtin_popcount(flips);
        if(left<slots)return 0;
        U size=read16(src+3),dims=read16(sheet+1);
        put_pair(p,src);p[2]=H(4<<((size>>4)&3));p[3]=H(4<<((size>>6)&3));
        p[4]=H((dims&255)*(dims>>8));
        p[5]=p[34]=(flips&1)?0xffff:1;p[6]=p[35]=(flips&2)?0xffff:1;
        p[7]=0xffff;r[3]=p[-2]=p[36]=H(angle);r[4]=p[-4]=p[53];
        r[1]=r[2]=p[-3]=p[-1]=0;sb=0;r[0]=bp-5;sr=UNSP_Z;
        return stop(0x28638,slots);
    }
    default:return 0;
    }
}

// Only an instruction address is translated here. RAM, return addresses
// and external reads remain those of the loaded cartridge. On a miss the
// caller resumes on the original word with no state change.
__attribute__((noinline))
U shared_block(U key,U *r,U &sr,U &sb,U &ip,U &at,int &cost,U left) {
    const U site=key&0x7ffff,delta=ip-site;
    U next=site,last=site,used;
    bool returns=false;
    if(key>>19) {
        switch(site) {
        case 0x3158f:case 0x315af:
            used=keyframe(r,sr,sb,next,last,cost,left);break;
        case 0x31d04:case 0xfedf:
            used=start_channel(r,sr,sb,next,last,cost,left);break;
        case 0x31d6f:case 0xff49:
            returns=true;
            used=finish_channel(r,sr,sb,next,last,cost,left);break;
        case 0x11395:case 0x280f0:case 0x28291:case 0x4b8f8:case 0x289ea:
            returns=site==0x4b8f8 || site==0x289ea;
            used=selector_entry(r,sr,sb,next,last,cost,left);break;
        case 0x1d629:case 0x1d7e8:case 0x1d812:case 0x1d82e:case 0x1d85f:
            used=selector_fields(r,sr,sb,next,last,cost,left);break;
        default:
            used=next_channel(r,sr,sb,next,last,cost,left);break;
        }
    } else {
        used=ark_hot(r,sr,sb,next,last,cost,left);
        // The conditional return at 0x12431 exists only at delta zero.
        returns=site==0x490f3 || site==0x4910f || site==0x3969f ||
                site==0x60a86 || site==0x25b3c;
    }
    if(used) {
        at=last+delta;
        ip=returns?next:next+delta;
    }
    return used;
}
