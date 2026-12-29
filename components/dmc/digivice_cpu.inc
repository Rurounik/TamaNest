// SPDX-License-Identifier: GPL-3.0-or-later
// Register/stack fast path for Digivice's pinned unSP program. Keep the
// logical PC in one register between bus transactions. Every instruction
// consumes exactly one slot, also at a page boundary. The reference core
// still handles MMIO, interrupts, RAM code and the less frequent forms.
// Flag and addressing semantics follow isa/unsp_{other,jumps,fxxx}.cpp.
static inline U nz(U sr,U v) {
    return (sr&~(UNSP_N|UNSP_Z)) | ((v&0x8000)>>6) | (H(v)?0:UNSP_Z);
}
static inline U nzsc(U sr,U x,U y,U v) {
    return nz(sr&~(UNSP_S|UNSP_C),v) | ((v&0x10000)>>10)
         | (((v>>9)^((x^y)>>8))&UNSP_S);
}
// Program two bytes per word through the original flash port. The RAM
// routine is writable. Compare it against the entire validated code copy,
// including the two latch waits. Never cross a page or a worker boundary.
unsigned upload_pairs(U budget) {
    auto &s=*cpu.m_core;
    U *r=s.m_r;
    U src=r[2],count=r[5],addr=state->address;
    if(!count || count>0xffff || budget<22 || audio_sp || !src || src>=RAM ||
       reg(0x7b41)!=0x12 || addr<PINNED || addr>=DV_BYTES-1 ||
       memcmp(ram+0x1ef,boot+2*(draw.upload-BOOT),56))return 0;
    U n=std::min<U>({count,budget/22,RAM-src,(BLOCK-addr%BLOCK)/2});
    if(!n)return 0;
    U status=read16(0x7b40);
    if(!(status&0x8000))return 0;
    // Port 0x12 writes raw bytes. Reserve the page once, before
    // touching the data or advancing the address and port latches.
    B *dst=sector(addr);
    if(!dst || io_error)return 0;
    dst+=addr%BLOCK;
    for(U i=0;i<n;i++) {
        U v=ram[src+i];
        dst[2*i]=B(v);dst[2*i+1]=B(v>>8);
    }
    reg(0x7b45)=ram[src+n-1]>>8;reg(0x7b40)=H(status);
    state->address+=2*n;
    r[1]=status;r[2]=src+n;r[5]=count-n;
    s.m_sb=(ram[src+n-1]>>4)&15;
    r[6]=nzsc(r[6],count-n+1,0xfffe,count-n+0x10000);
    pc=0x20a;r[7]=r[5]?0x1ef:0x20b;
    s.m_icount=r[5]?96:98;
    return n*22;
}

// The 25th sends pairs of LED bits from a RAM routine during evolution.
// Each complete iteration shifts two words and updates one GPIO latch.
// There is no external edge consumer on this model. Recheck the code in
// RAM on every entry and preserve the exact state at a slice boundary.
unsigned led_pairs(unsigned budget) {
    auto &s=*cpu.m_core;
    U *r=s.m_r;
    unsigned left=r[4];
    if(model!=DV_25 || !left || left>16 || budget<39 || audio_sp ||
       fnv(ram+0xc8c,2*(0xcb6-0xc8c))!=0xd32f2623)return 0;
    const unsigned all=52*left-13;
    const unsigned n=budget>=all?left:budget/52;
    if(!n)return 0;
    H &a=ram[0xd3e],&b=ram[0xd3f];
    U sb=s.m_sb;
    for(unsigned i=0;i<n;i++) {
        U l=a>>15,h=b>>15;
        r[2]=r[5]|(l<<14)|(h<<15);
        sb=(((sb>>1)<<2)|(l<<1)|h)&15;
        a=H(a<<1);b=H(b<<1);
    }
    s.m_sb=sb;
    r[1]=0;r[4]-=n;
    r[6]=nzsc(r[6],1,0xfffe,0x10000);
    const bool last=r[4]==0;
    reg(0x7889)=H(last?r[2]:r[5]);
    r[7]=last?0xcb6:0xc8c;
    pc=last?0xcaf:0xcb5;
    s.m_icount=96;
    return 52*n-(last?13:0);
}

static inline bool taken(U f,U sr) {
    if(f<8) return ((sr>>(6+(f>>1)))^~f)&1;
    if(f<10) return ((sr&(UNSP_Z|UNSP_C))==UNSP_C)==bool(f&1);
    if(f<12) return (!(sr&(UNSP_Z|UNSP_S)))==bool(f&1);
    if(f<14) return bool(((sr>>2)^sr)&UNSP_S)==bool(f&1);
    return true;
}

// Batch whole iterations of the 32-bit restoring division. Intermediate
// scratch words are private to this non-interruptible run. Commit them
// exactly once, including the last flags and shift bit, at a slice edge.
static unsigned divide_loop(U *r,H *bp,U &sr,U &sb,unsigned left,bool once) {
    U den=(U(bp[10])<<16)|bp[9],rem=(r[2]<<16)|r[1];
    U q=(U(bp[3])<<16)|bp[2],used=0;
    H count=bp[11];
    bool take;
    do {
        take=rem>=den;
        used+=(rem>>16)==(den>>16)?(take?27:22):(take?25:19);
        if(take)rem-=den;
        q=(q<<1)|take;
        sb=((den>>29)<<1)|(rem>>31);
        rem<<=1;
        --count;
    } while(!once && !(count&0x8000) && used+27<=left);
    bp[3]=q>>16;bp[2]=H(q);
    r[1]=H(rem);r[2]=rem>>16;r[3]=take?H(q):bp[9];
    r[4]=bp[11]=count;
    sr=nzsc(sr,count,0xffff,U(count)+0x10000);
    return used;
}

// Verified compiler helpers only. Complete their ordinary return, with
// all guest stack writes intact, or use normal decode on a short slice.
static inline uint64_t load_quad(const H *p) {
    uint64_t v;
    memcpy(&v,p,sizeof v);
    return v;
}

static unsigned product64(U *r,H *bp) {
    const uint64_t value=load_quad(bp+7)*load_quad(bp+11);
    unsigned slots=24+18*bool(bp[7])+19*bool(bp[8])+10*bool(bp[9]);
    memcpy(bp,&value,sizeof value);
    for(unsigned i=0;i<4;i++)r[i+1]=bp[i];
    return slots;
}
// The left shift returns four limbs but leaves the two low scratch
// limbs at the whole-word stage and stores the high two after shifting.
static unsigned logical_shift64(U *r,H *sp,U &sb) {
    const unsigned n=sp[7]&63;
    uint64_t v=load_quad(sp+3);
    uint64_t shifted=v<<n,whole=v<<(n&48);
    sp[-1]=H(n);sp[0]=H(r[5]);
    sp[3]=H(whole);sp[4]=H(whole>>16);
    sp[5]=H(shifted>>32);sp[6]=H(shifted>>48);
    r[1]=H(shifted);r[2]=H(shifted>>16);r[3]=sp[5];r[4]=sp[6];
    sb=n&15;
    static constexpr unsigned cost[]={27,37,36,34};
    return cost[n>>4];
}
static unsigned arithmetic_shift64(U *r,H *bp) {
    // The library first shifts whole words on the stack, then returns
    // the final partial shift in registers. Only the third word is saved mid-shift.
    const unsigned n=bp[11]&63;
    const bool positive=!(bp[10]&0x8000);
    const unsigned half=n>32,word=n-32*half>=16;
    unsigned bits=n-32*half-16*word;
    uint64_t v=load_quad(bp+7);
    const uint64_t result=uint64_t(int64_t(v)>>n);
    v=uint64_t(int64_t(v)>>(n-bits));
    bp[3]=H(bits);
    bp[7]=H(v);bp[8]=H(v>>16);
    bp[9]=H(result>>16);bp[10]=H(v>>48);
    for(unsigned i=0;i<4;i++)r[i+1]=H(result>>(16*i));
    return 26+half*(11+positive)+word*(12+positive);
}

// Each equal upper limb continues the guest comparison. The first
// different limb ends it. Keep every branch slot and the reversed
// quotient word layout even if this slice stops before the final bit.
static unsigned divide64(U *r,H *bp,U &sr,U &sb,unsigned left) {
    uint64_t num=load_quad(bp+7),den=load_quad(bp+11);
    uint64_t quotient=(uint64_t(bp[0])<<48)|(uint64_t(bp[1])<<32)|(U(bp[2])<<16)|bp[3];
    H count=bp[15];
    U used=0;
    bool sub;
    do {
        sub=num>=den;
        U hi=U((num^den)>>32);
        bool lo=U(num^den)>>16;
        U slots=hi>>16?19u+sub:hi?24u+sub:lo?29u+sub:34u;
        if(sub)num-=den;
        quotient=(quotient<<1)|sub;
        sb=U((num>>61)<<1)|(num>>63);
        num<<=1;--count;
        used+=slots+(sub?23:15)+((count&0x8000)?5:6);
    } while(!(count&0x8000) && used+63<=left);
    for(unsigned i=0;i<4;i++)bp[3-i]=H(quotient>>(16*i));
    memcpy(bp+7,&num,sizeof num);
    r[1]=bp[7];r[2]=bp[8];r[3]=sub?bp[3]:bp[9];r[4]=bp[15]=count;
    sr=nzsc(sr,count,0xffff,count+0x10000);
    return used;
}

// The display list sorts pairs of pointers by 32-bit keys. Handle one
// complete comparison at a time. Only ordinary, non-aliasing RAM below
// this stack frame qualifies. Unusual layouts and short slices fall back.
static unsigned order_pair(U *r,H *mem,U &sr,U &sb) {
    const U frame=r[5];
    if(frame>=RAM-20)return 0;
    H *bp=mem+frame;
    const U i=bp[0],n=bp[19],at=bp[17]+2*i;
    if(bp[1] || bp[18] || bp[20] || i+1>=n || !at || at+3>=frame)return 0;
    H *list=mem+at;
    const U a=list[0],b=list[2];
    if(list[1] || list[3] || !a || !b || a+1>=frame || b+1>=frame)return 0;
    const U left=mem[a]|(U(mem[a+1])<<16),right=mem[b]|(U(mem[b+1])<<16);
    bp[4]=i;bp[5]=0;bp[6]=n-1;bp[7]=0;
    bp[8]=H(left);bp[9]=left>>16;bp[10]=H(right);bp[11]=right>>16;
    const bool same_high=bp[9]==bp[11];
    const bool swap=left>right;
    if(swap) {
        list[0]=bp[2]=b;bp[3]=0;list[2]=a;bp[12]=i;bp[13]=0;
    }
    // The zero-index swap only compares, then jumps back to the loop.
    const bool back=swap && i;
    r[1]=swap?b:i;r[2]=swap?0:bp[9];
    bp[0]=back?i-1:swap?0:i+1;
    r[3]=swap && !i?at+1:bp[0];r[4]=0;
    sr=swap?nzsc(sr&0x3ff,0,65535,65536):nzsc(sr&0x3ff,0,0,0);
    sb=0;
    if(!swap)return same_high?70:62;
    return (i?130:124)-(same_high?0:4);
}

// Keep infrequent entry points out of the stack-load loop. Only commit
// the guest PC and flags when the entire selected span actually ran.
__attribute__((noinline))
unsigned native_bp(U ip,U sr,H word,unsigned budget) {
    auto &s=*cpu.m_core;
    U *r=s.m_r,at=ip;
    H *mem=ram;
    const H *code=reinterpret_cast<const H *>(boot);
    unsigned initial=budget;
    int cost=0;
    if(word==0x9600 && ip==math_loop && budget>180 && memo) {
        unsigned used=reuse(ip,sr,budget);
        if(used)return used;
    }
    // Only visit the matching span. The inner checks still verify the
    // complete word PC, opcode, slice and data, including hash collisions.
    switch(draw.route(ip)) {
    case DrawOps::Path::RowCopy: {
        // The selector copies words forward and updates two 32-bit
        // counters. Keep partial progress observable at any slice boundary.
        U bp=r[5];
        if(!bp || bp>=RAM-22 || budget<33)return 0;
        H *p=mem+bp+(word&63);
        U pos=pair(p+4),left=p[6];
        if(!left || p[7])return 0;
        U n=std::min<U>(left,budget/33);
        U src=(pair(p)+pos)&0x3fffff,dst=(pair(p+2)+pos)&0x3fffff;
        if(dst+n>bp || (src+n>bp && (src<BOOT || src+n>BOOT+PINNED/2)))return 0;
        const H *in=src<BOOT?mem+src:code+(src-BOOT);
        // Overlapping ranges deliberately see earlier writes.
        for(U j=0;j<n;j++)mem[dst+j]=in[j];
        mem[bp+(code[ip-BOOT+8]&63)]=mem[dst+n-1];
        put_pair(p+4,pos+n);p[6]=H(left-n);
        r[1]=p[4];r[2]=p[5];r[3]=r[4]=p[6];
        sr=nzsc(sr&0x3ff,p[6],65535,p[6]+65536);
        at=ip+32;cost=p[6]?4:2;
        if(!p[6])ip+=33;
        budget-=n*33;break;
    }
    case DrawOps::Path::TileSize:
        // Cell stride from the live texture descriptor. Read the actual
        // dimension table in the mounted program, including custom tables.
        if(ip==draw.tile_size && r[5]<RAM-47 && budget>=56) {
            H *p=mem+r[5];
            const U src=pair(p)+3;
            if((src<RAM && src>=3 && (src<r[5] || src>r[5]+47)) ||
               (src-BOOT<0x400000-BOOT && H(src)>=3)) {
                // Real evolution descriptors also live in the paged
                // window. Resolve this one word through the live bank.
                U flags=src<RAM?mem[src]:read16(src);
                const U table=0x50000|code[ip-BOOT+25],index=(flags>>4)&15;
                const U width=code[table-BOOT+index];
                if(width>0xfff)return 0;
                p[45]=2*((flags&3)+1);p[46]=0;p[47]=index&3;
                r[1]=5;r[2]=H(table+index);r[3]=s.m_sb=0;
                p[14]=r[4]=H(p[45]*width);p[15]=0;
                sr=(sr&63)|0x1400|UNSP_Z;
                budget-=56;at=ip+56;ip+=57;cost=6;break;
            }
        }
        return 0;
    case DrawOps::Path::RootStep:
        if(ip==draw.root_step && !audio_sp && budget>=94) {
            U used=ark_root_step(r,mem,sr,s.m_sb,budget,ip);
            if(used){budget-=used;at=ip+26;ip+=27;cost=6;break;}
        }
        return 0;
    case DrawOps::Path::Actor:
        if(ip==draw.actor && budget>=72 && !audio_sp && ark_actor(r,mem,sr,ip,at,cost)) {
            budget-=72;break;
        }
        return 0;
    case DrawOps::Path::Walk:
        if(word==0x9630 && budget>=75 &&
           (ip==draw.walk[0] || ip==draw.walk[1] || ip==draw.walk[2]) &&
           ark_walk(r,mem,sr,s.m_sb,ip,at,cost)) {
            budget-=75;break;
        }
        return 0;
    case DrawOps::Path::TransformArgs:
        if((ip==draw.transform_args[0] || ip==draw.transform_args[1] ||
            ip==draw.transform_args[2]) && budget>=24 && !audio_sp) {
            U used=ark_transform_args(r,mem,sr,s.m_sb,ip,at,budget);
            if(used){budget-=used;cost=6;break;}
        }
        return 0;
    case DrawOps::Path::InitArgs:
        if(ip==draw.init_args && budget>=4 && !audio_sp) {
            U used=ark_init_args(r,mem,sr,ip,at,cost,budget);
            if(used){budget-=used;break;}
        }
        return 0;
    case DrawOps::Path::InitFlags:
        if(ip==draw.init_flags && budget>=68 && ark_init_flags(r,mem,sr)) {
            ip+=75;at=ip-1;cost=6;budget-=68;break;
        }
        return 0;
    case DrawOps::Path::Dimensions:
        if(ip==draw.dimensions && budget>=54) {
            U used=ark_dimensions(r,mem,sr,s.m_sb,code);
            if(used){ip+=59;at=ip-1;cost=6;budget-=used;break;}
        }
        return 0;
    case DrawOps::Path::Child:
        if(ip==draw.child && budget>=27 && !audio_sp) {
            U used=ark_child(r,mem,sr,s.m_sb,code,ip,at,cost,budget);
            if(used){budget-=used;break;}
        }
        return 0;
    case DrawOps::Path::Parent:
        if(ip==draw.parent && budget>=31 && !audio_sp) {
            U used=ark_parent(r,mem,sr,ip,at,budget);
            if(used){budget-=used;cost=9;break;}
        }
        return 0;
    case DrawOps::Path::Append:
        if(ip==draw.append && budget>=15) {
            U used=ark_append(r,mem,sr,s.m_sb,budget);
            if(used){budget-=used;at=ip+69;ip+=70;cost=6;break;}
        }
        return 0;
    case DrawOps::Path::Factors:
        if(ip==draw.factors && budget>=34 && !audio_sp && ark_factors(r,mem,sr,s.m_sb,ip)) {
            budget-=34;at=ip+38;ip=draw.mul;cost=9;break;
        }
        return 0;
    case DrawOps::Path::Coord:
        if(ip==draw.coord && budget>=24 && !audio_sp && ark_coord(r,mem,sr,s.m_sb)) {
            budget-=24;at=0x123fa;ip=0x60eeb;cost=9;break;
        }
        return 0;
    case DrawOps::Path::SumWords: {
        U used=sum_guest_words(r,sr,budget);
        if(used){budget-=used;at=ip+15;cost=4;break;}
        return 0;
    }
    case DrawOps::Path::Glyph: {
        // Batch packing the layer, tile index and the next two arguments.
        // The ROM call that actually emits the glyph remains a boundary.
        U bp=r[5],sp=r[0];
        if(budget<20 || bp>=RAM-22 || sp<3 || sp>=bp || !bp)return 0;
        H *p=mem+bp;
        p[19]=H((p[5]<<8)|((p[22]-1)&255));
        r[2]=mem[sp-1]=H(bp+7);r[3]=mem[sp]=0;r[4]=sp;r[0]=sp-2;
        s.m_sb=(p[5]>>8)&15;sr&=0xfc00;
        budget-=20;at=ip+24;ip+=25;cost=6;break;
    }
    case DrawOps::Path::Advance:
        if(budget>=10 && read_label_word(r,sr,0,22)) {
            budget-=10;at=ip+10;ip+=11;cost=6;break;
        }
        return 0;
    case DrawOps::Path::Indices:
        if(model==DV_25 && ip==draw.indices[0]) {
            if(budget>=10 && read_label_word(r,sr,16,5)) {
                budget-=10;at=ip+10;ip+=11;cost=6;break;
            }
            return 0;
        }
        if((ip==draw.indices[0] || ip==draw.indices[1]) && budget>=23) {
            U used=ark_indices(r,mem,sr,ip,at,budget);
            if(used){budget-=used;cost=4;break;}
        }
        return 0;
    case DrawOps::Path::Origin:
        if(ip==draw.origin && budget>=39 && !audio_sp && ark_origin(r,mem,sr,ip,at)) {
            budget-=39;cost=9;break;
        }
        return 0;
    case DrawOps::Path::Angle:
        if(ip==draw.angle && budget>=95 && !audio_sp && ark_angle(r,mem,sr,s.m_sb,ip,at)) {
            budget-=95;cost=9;break;
        }
        return 0;
    case DrawOps::Path::AngleResult:
        if(ip==draw.angle_result && budget>=35 && !audio_sp && ark_angle_result(r,mem,sr,ip,at)) {
            budget-=35;cost=6;break;
        }
        return 0;
    case DrawOps::Path::SkipFade:
        if(ip==draw.skip_fade && budget>=16) {
            U used=ark_skip_fade(r,mem,sr,s.m_sb,ip,at);
            if(used){budget-=used;cost=5;break;}
        }
        return 0;
    case DrawOps::Path::Bright:
        if(word==0x980a && budget>=8) {
            U used=ark_bright(r,mem,sr,s.m_sb,ip,at,budget);
            if(used){budget-=used;cost=5;break;}
        }
        return 0;
    case DrawOps::Path::EffectCell:
        if(ip==draw.effect_cell && budget>=41 && !audio_sp) {
            U used=ark_effect_cell(r,mem,sr,s.m_sb,ip,at,budget);
            if(used){budget-=used;cost=9;break;}
        }
        return 0;
    case DrawOps::Path::Shade:
        if(ip==draw.shade && budget>=8) {
            U used=ark_shade(r,mem,sr,s.m_sb,ip,at,budget);
            if(used){budget-=used;cost=5;break;}
        }
        return 0;
    case DrawOps::Path::ArkFill:
        if(ip==draw.ark_fill && budget>=69 && ark_ram_fill(r,sr,ip,at,cost)) {
            budget-=69;break;
        }
        return 0;
    case DrawOps::Path::ArkSearch:
        if(ip==draw.ark_search && budget>=21) {
            U used=ark_lookup(r,mem,sr,s.m_sb,code,ip,at,cost,budget);
            if(used){budget-=used;break;}
        }
        return 0;
    case DrawOps::Path::Window:
        if(ip==draw.window && budget>=70 && !audio_sp) {
            U used=ark_window(r,mem,sr,s.m_sb,budget);
            if(used){budget-=used;ip+=162;at=ip-1;cost=6;break;}
        }
        return 0;
    case DrawOps::Path::Axes:
        if(ip==draw.axes && budget>=867) {
            U used=ark_axes(r,mem,sr,s.m_sb,ip,budget);
            if(used){budget-=used;at=ip-1;cost=6;break;}
        }
        return 0;
    case DrawOps::Path::Bank:
        if((ip==draw.bank[0] || ip==draw.bank[1] || ip==draw.bank[2]) &&
           budget>=37 && !audio_sp) {
            U used=ark_bank(r,mem,sr,s.m_sb,ip,budget,ip==draw.bank[0]?0:ip==draw.bank[1]?1:2);
            if(used){budget-=used;ip+=used==39?26:22;at=ip-1;cost=6;break;}
        }
        return 0;
    case DrawOps::Path::PaletteRow:
        if(ip==draw.palette_row && budget>=49 && ark_palette_row(r,mem,sr,s.m_sb)) {
            budget-=49;ip+=51;at=ip-1;cost=6;break;
        }
        return 0;
    case DrawOps::Path::Div16:
        if(ip==draw.div16 && budget>=49 && !audio_sp) {
            U used=ark_divide(r,mem,sr,s.m_sb,ip,at,budget);
            if(used){budget-=used;cost=8;break;}
        }
        return 0;
    case DrawOps::Path::Magnitude:
        if(ip==draw.magnitude && budget>=87 && !audio_sp && ark_magnitude(r,mem,sr,ip)) {
            budget-=87;ip+=40;at=ip-1;cost=6;break;
        }
        return 0;
    case DrawOps::Path::History:
        if(ip==draw.history && budget>=1124 && !audio_sp) {
            U used=ark_history(r,mem,sr,s.m_sb,budget);
            if(used){budget-=used;ip+=197;at=ip-1;cost=6;break;}
        }
        return 0;
    case DrawOps::Path::Length:
        if((ip==draw.length || ip==draw.vector) && hw.mul64 && hw.shift64 && budget>=237 && !audio_sp) {
            U used=ark_length(r,mem,sr,s.m_sb,budget,ip);
            if(used){budget-=used;ip+=ip==draw.vector?132:119;at=ip-1;cost=6;break;}
        }
        return 0;
    case DrawOps::Path::Opacity:
        if(budget>=78 && !audio_sp) {
            U used=object_opacity(r,mem,sr,s.m_sb);
            if(used){budget-=used;ip+=97;at=ip-1;cost=6;break;}
        }
        return 0;
    case DrawOps::Path::Descriptor:
        if(budget>=237 && !audio_sp) {
            U used=object_descriptor(r,mem,sr,s.m_sb);
            if(used){budget-=used;ip+=256;at=ip-1;cost=6;break;}
        }
        return 0;
    case DrawOps::Path::Attributes:
        if(ip==draw.attributes && budget>=144) {
            U used=ark_attributes(r,mem,sr,s.m_sb);
            if(used){budget-=used;ip+=168;at=ip-1;cost=6;break;}
        }
        return 0;
    case DrawOps::Path::Channels:
        if((ip==draw.channels[0] || ip==draw.channels[1] || ip==draw.channels[2]) && budget>=157) {
            U used=ark_channels(r,mem,sr,s.m_sb,code,ip,at,cost,budget);
            if(used){budget-=used;break;}
        }
        return 0;
    case DrawOps::Path::ArkScale:
        if(ip==draw.ark_scale && budget>=119 && !audio_sp) {
            U used=ark_scale64(r,mem,sr,ip,at,cost);
            if(used){budget-=used;break;}
        }
        return 0;
    case DrawOps::Path::ArkAlloc:
        if(ip==draw.ark_alloc && budget>=42) {
            U used=ark_slots(r,mem,sr,s.m_sb,code,ip,at,cost,budget);
            if(used){budget-=used;break;}
        }
        return 0;
    case DrawOps::Path::ArkDesc:
        if((ip==draw.ark_desc || ip==draw.ark_map || ip==draw.ark_xy ||
            ip==draw.ark_pose || ip==draw.copy12[0] || ip==draw.copy12[1]) &&
           budget>=33) {
            U used=ark_copy(r,mem,sr,ip,at,cost,budget);
            if(used){budget-=used;break;}
        }
        if(word==0x9800 && (ip==draw.copy12[0] || ip==draw.copy12[1]) &&
           budget>=396 && copy_matrix(r,mem,sr)) {
            budget-=396;at=ip+32;ip+=33;cost=2;break;
        }
        return 0;
    case DrawOps::Path::ArkObj:
        if(ip==draw.ark_obj && budget>=38 && ark_tile(r,mem,sr,ip)) {
            budget-=38;at=ip+21;ip+=22;cost=2;break;
        }
        return 0;
    case DrawOps::Path::ArkZero:
        if(ip==draw.ark_zero && budget>=19) {
            U used=ark_clear(r,mem,sr,s.m_sb,budget);
            if(used){budget-=used;at=ip+19;cost=4;break;}
        }
        return 0;
    case DrawOps::Path::Rotate:
        if(ip==draw.rotate && budget>=140 && !audio_sp &&
           rotate_center(r,mem,sr,s.m_sb,ip)) {
            budget-=140;at=ip+75;ip+=76;cost=6;break;
        }
        return 0;
    case DrawOps::Path::Text:
        if(ip==draw.text && budget>=56) {
            U used=text_advance(r,mem,sr,s.m_sb);
            if(used) {budget-=used;at=ip+(model==DV_25?63:69);ip-=(model==DV_25?31:35);cost=5;break;}
        }
        return 0;
    case DrawOps::Path::Center:
        if((ip==draw.center[0] || ip==draw.center[1] || ip==draw.center[2]) && budget>=61) {
            U used=text_center(r,mem,sr,s.m_sb,code+(ip-BOOT));
            if(used) {budget-=used;ip+=(ip==draw.center[0]?81:83);at=ip-1;cost=6;break;}
        }
        return 0;
    case DrawOps::Path::Record:
        if(word==0x9409 && ip==draw.record && budget>=148 &&
           menu_record(r,mem,sr,s.m_sb,ip,code[ip-BOOT+8])) {
            budget-=148;at=ip+135;ip+=136;cost=6;break;
        }
        return 0;
    case DrawOps::Path::Children:
        if(word==0x9800 && ip==draw.children && budget>=98) {
            U used=menu_children(r,mem,sr,ip,at,cost,budget);
            if(used) {budget-=used;break;}
        }
        return 0;
    case DrawOps::Path::Find:
        if(word==0x9802 && ip==draw.find && budget>=61) {
            U used=menu_find(r,mem,sr,code+(ip-BOOT),ip,at,cost,budget);
            if(used) {budget-=used;break;}
        }
        return 0;
    case DrawOps::Path::High:
        if(word==0x9802 && (ip==draw.high || ip==draw.low) && budget>=26 &&
           r[5]<RAM-21 && mem[r[5]+2]<12 && !mem[r[5]+21]) {
            // Min/max over the sensor's rolling sample window. The
            // guest keeps both winning indices in a single word. Stop
            // before any partial iteration or overlapping stack buffer.
            H *bp=mem+r[5];
            U base=bp[20];
            if(!base || base>=RAM-34 || (base<r[5]+22 && base+34>=r[5]))return 0;
            bool high=ip==draw.high;
            U addr=base+(high?34:33);
            do {
                U j=bp[2],v=mem[base+3+j];
                bool wins=high?int16_t(v)>int16_t(mem[addr]):int16_t(v)<int16_t(mem[addr]);
                unsigned used=wins?(high?60:59):26;
                if(used>budget) {
                    if(initial==budget)return 0;
                    break;
                }
                if(wins) {
                    mem[addr]=H(v);
                    H &index=mem[base+25];
                    index=high?H((index&255)|(j<<8)):H((index&0xff00)|j);
                    r[2]=base+25;r[3]=0;
                } else {r[2]=v;r[3]=addr;}
                r[4]=bp[2]=H(j+1);
                s.m_sb=0;sr=ip>>16;
                at=ip+60;cost=4;
                budget-=used;
            } while(budget>=26 && bp[2]<12);
            break;
        }
        return 0;
    case DrawOps::Path::Scan:
        if(word==0x9600 && ip==draw.scan && budget>=20) {
            U used=scan_resources(r,mem,sr,code,budget);
            if(used) {budget-=used;at=ip+24;cost=4;break;}
        }
        return 0;
    case DrawOps::Path::Cells:
        if(word==0x9804 && ip==draw.cells && budget>=99) {
            U used=menu_cells(r,mem,sr,code+(ip-BOOT),ip,at,cost,budget);
            if(used) {budget-=used;break;}
        }
        return 0;
    case DrawOps::Path::Slots:
        if(word==0x9803 && ip==draw.slots && budget>=43) {
            U used=menu_slots(r,mem,sr,s.m_sb,ip,at,cost,budget);
            if(used) {budget-=used;break;}
        }
        return 0;
    case DrawOps::Path::Stack:
        if(word==0x9800) {
            if(ip==draw.particles && budget>=92 && move_particles(r,mem,sr)) {
                budget-=92;at=ip+91;ip+=92;cost=6;break;
            }
            if(ip==draw.spin && budget>=8 &&
               r[5]<RAM && mem[r[5]]<40) {
                // The eight instructions only increment a stack counter.
                // Keep the guest's final comparison and hardware read.
                U count=mem[r[5]],n=std::min<U>(40-count,budget/8);
                r[4]=mem[r[5]]=count+n;
                sr=nzsc(sr,count+n-1,1,count+n);
                budget-=8*n;at=ip+7;cost=4;break;
            }
            if(ip==order_loop && budget>=130) {
                // Each comparison updates the live cursor and any swapped
                // entries. Stop before the first partial or aliasing pair.
                do {
                    unsigned slots=order_pair(r,mem,sr,s.m_sb);
                    if(!slots)break;
                    budget-=slots;at=ip+147;cost=5;
                } while(budget>=130);
                if(cost)break;
            }
            if((ip==hw.div64 || ip+0x17e==hw.div64) &&
               budget>=63 && r[5]<RAM-15) {
                budget-=divide64(r,mem+r[5],sr,s.m_sb,budget);
                if(r[4]&0x8000) {at=ip+76;ip+=79;cost=4;}
                else {at=ip+77;cost=5;}
                break;
            }
        }
        return 0;
    case DrawOps::Path::Stage:
        if((word==0x980d || word==0x9815) && budget>=37 &&
           ip==draw.stage[word==0x9815]) {
            unsigned slots=stage_matrix(r,mem,sr,word&63,code[ip-BOOT+9],budget);
            if(slots) {
                budget-=slots;at=ip+40;
                if(r[3])cost=4;
                else {ip+=41;cost=2;}
                break;
            }
        }
        return 0;
    case DrawOps::Path::Place:
        if(word==0x9600 && ip==draw.place && budget>=43 &&
           place_object(r,mem,sr,code[ip-BOOT+28])) {
            budget-=43;at=ip+45;ip+=46;cost=6;break;
        }
        return 0;
    case DrawOps::Path::Emit:
        if(word==0x961c && ip==draw.emit && budget>=216) {
            unsigned slots=emit_object(r,mem,sr,s.m_sb);
            if(slots) {budget-=slots;at=ip+231;ip+=232;cost=6;break;}
        }
        return 0;
    case DrawOps::Path::TurnEmit:
        if(ip==draw.turn_emit && budget>=216) {
            U slots=emit_object<true>(r,mem,sr,s.m_sb);
            if(slots) {budget-=slots;at=ip+231;ip+=232;cost=6;break;}
        }
        return 0;
    case DrawOps::Path::TurnTile:
        if(ip==draw.turn_tile && budget>=38 && ark_tile<true>(r,mem,sr,ip)) {
            budget-=38;at=ip+21;ip+=22;cost=2;break;
        }
        return 0;
    case DrawOps::Path::TurnBegin:
        if(ip==draw.turn_begin && budget>=32) {
            U used=turn_begin(r,mem,sr,ip,at,cost);
            if(used){budget-=used;break;}
        }
        return 0;
    case DrawOps::Path::TurnXy:
        if(ip==draw.turn_xy && budget>=24 && turn_xy(r,mem,sr)) {
            budget-=24;at=ip+26;ip+=27;cost=6;break;
        }
        return 0;
    case DrawOps::Path::Lookup:
        if(ip==draw.lookup && budget>=123 && !audio_sp) {
            U used=lookup_rows(r,mem,sr,s.m_sb,budget);
            if(used){budget-=used;at=ip+121;cost=5;break;}
        }
        return 0;
    case DrawOps::Path::Copy:
        if(word==0x980a && ip==draw.copy && budget>=24) {
            unsigned slots=palette_run(r,mem,sr,budget);
            if(slots) {budget-=slots;at=ip+25;cost=4;break;}
        }
        return 0;
    case DrawOps::Path::Fade:
        if(word==0x980a && ip==draw.fade && budget>=68) {
            unsigned slots=fade_run(r,mem,sr,s.m_sb,budget);
            if(slots) {budget-=slots;at=ip+71;cost=5;break;}
        }
        return 0;
    default:return 0;
    }
    r[6]=(sr&0xffc0)|(ip>>16);r[7]=H(ip);
    pc=at;s.m_icount=100-cost;
    return initial-budget;
}

// Exact fast path for D-Ark accelerometer transfers. The emulated
// controller is always ready. Validate both pollers and both transfer
// routines at open. Keep ordinary bus side effects, all scratch words
// and the exact instruction budget, including the final-byte ACK.
// Anything outside a short, non-overlapping RAM transfer falls back.
unsigned imu_transfer(U ip,U *r,unsigned left) {
    const bool rd=ip==draw.sensor+104;
    if(!draw.sensor || (!rd && ip!=draw.sensor) || r[0]<7 || r[0]>=RAM-6)return 0;
    H *sp=ram+r[0];
    U n=sp[4],addr=sp[5];
    if(!n || n>6 || sp[6] || !addr || addr+n>RAM || (addr<r[0]+7 && addr+n>r[0]-7) || sp[3]!=0x30)return 0;
    unsigned used=rd?86+65*n:85+64*n;
    if(used>left)return 0;
    H ctrl=rd?0x90:0xd0;
    H port=reg(0x78c0)|0x90;
    write16(0x78c0,port);
    write16(0x78c1,ctrl);
    write16(0x78c3,sp[3]);
    write16(0x78c1,ctrl|0x20);
    for(unsigned i=0;i<n;i++) {
        if(rd) {
            if(i+1==n)write16(0x78c0,port&~0x80);
            ram[addr+i]=read16(0x78c3);
        } else write16(0x78c3,ram[addr+i]);
    }
    write16(0x78c1,ctrl);
    sp[-7]=1000;sp[-6]=ctrl;sp[-5]=H(r[0]-2);
    sp[-4]=H((rd?0x140:0x100)|(ip>>16));sp[-3]=H(ip+(rd?76:71));
    sp[-2]=H(n);sp[-1]=100;sp[0]=H(r[5]);sp[5]=H(addr+n);
    r[1]=r[4]=0;r[2]=ctrl;r[3]=0x78c1;
    return used;
}

#include "digivice_hot.inc"

// Read one word of a 25th animation channel. The cursor and local
// scratch are visible to the next guest call. Check all addresses before
// changing either. Banked ROM words use the normal cartridge mapping.
bool animation_word(U *r,U &sr) {
    U bp=r[5];
    if(bp>=RAM-73)return false;
    H *p=ram+bp;
    U desc=pair(p+72);
    if(!desc || desc+13>=bp || desc>=RAM)return false;
    H *cursor=ram+desc+12;
    U before=pair(cursor),address=before+pair(p+3),src=address&0x3fffff;
    if((src>=bp && src<BOOT) || src==desc+12 || src==desc+13)return false;
    H v=src<bp?ram[src]:read16(src);
    if(io_error)return false;
    std::fill_n(p+5,7,H(0));
    put_pair(p+67,before);put_pair(cursor,before+1);
    put_pair(p+3,address+1);p[12]=v;
    r[1]=H(address);r[2]=address>>16;r[3]=H(address+1);r[4]=v;
    sr=nz(nzsc((sr&0x3ff)|((r[2]&63)<<10),r[2],0,r[2]+(r[1]==65535)),v);
    return true;
}

// Enter only with no serviceable interrupt. All possible exits to the
// bus occur before modifying the guest, including post-increment modes.
template<bool trace=false>
unsigned local_run(unsigned budget) {
    auto &s=*cpu.m_core;
    U *const r=s.m_r;
    H *const mem=ram;
    // A recording may use an arithmetic shortcut only if it also records
    // all guest memory dependencies, including the caller's return PC.
    const U entry_sp=r[0];
    auto load=[&](U i) {
        H value=mem[i];
        if constexpr(trace)memo->read(i,value);
        return value;
    };
    auto store=[&](U i,H value) {
        if constexpr(trace)memo->write(i);
        mem[i]=value;
    };
    const H *const code=reinterpret_cast<const H *>(boot);
    U ip=cpu.pc(),sr=r[6],at=ip;
    const U initial=budget;
    int cost=0;
    while(budget && ip-BOOT<PINNED/2-1) {
        const H op=code[ip-BOOT];
        if constexpr(!trace) {
            U key=draw.hot_key(ip);
            if(__builtin_expect(key!=0,0) && !audio_sp &&
               (!realtime || budget>=(key>>19?384u:512u))) {
                U used=shared_block(key,r,sr,s.m_sb,ip,at,cost,budget);
                if(used){budget-=used;continue;}
            }
        }
        if(!trace && op==0x4640 && ip==draw.settle && r[3] && r[3]<=0xffff && budget>=60) {
            // Eleven iterations of an instruction-only settling loop.
            U n=std::min<U>(r[3],budget/60);
            r[3]-=n;r[2]=0;sr=nzsc(sr,0,65535,65536);
            budget-=60*n;at=ip+9;cost=4;continue;
        }
        const U a=(op>>9)&7, f=op>>12, mode=(op>>6)&7, n=(op>>3)&7, b=op&7, k=op&63;
        U next=ip+1,executed=ip;
        if((op&0xb1c0)==0x9000 && a<6) {
            // The compiler emits long runs of stack copies. Decode only
            // BP accesses here. A branch, hardware hook, out-of-range
            // operand or end of the slice always leaves this path.
            H word=op;
            for(;;) {
                U dest=(word>>9)&7;
                if constexpr(trace) {
                    // A long fixed-point calculation can straddle a worker
                    // slice. End at a loop head and revalidate every segment.
                    if(ip==math_loop && initial-budget>=720)goto done;
                    if(ip==draw.second_step && r[5]>=24 && r[5]<RAM-13 && budget>=94) {
                        // The second copy of the transform step can occur
                        // inside a memo recording. Keep the caller's actual
                        // return PC and track every live input and scratch
                        // word. The short divider uses three fewer words.
                        U bp=r[5];
                        for(U j:{0u,1u,12u,13u})load(bp+j);
                        bool wide=pair(mem+bp) && pair(mem+bp+12) &&
                            __builtin_clz(pair(mem+bp))>__builtin_clz(pair(mem+bp+12));
                        U flags=(sr&0xffc0)|(ip>>16);
                        U used=ark_root_step(r,mem,flags,s.m_sb,budget,ip);
                        if(used) {
                            for(U j=bp-(wide?20:17);j<=bp+8;j++)if(j!=bp+4)memo->write(j);
                            sr=flags;budget-=used;at=ip+26;ip+=27;cost=6;
                            if(memo->overflow)goto done;
                            break;
                        }
                    }
                } else if(__builtin_expect(draw.has_bp(ip),0)) {
                    // Leave the PC on the first unexecuted instruction.
                    // A fresh worker turn has room for the verified span
                    // and services pending interrupts before retrying.
                    if(realtime && (budget<256 || (pace.verified && ip==math_loop && budget<1280))) {unspent=budget;goto done;}
                    U used=native_bp(ip,sr,word,budget);
                    if(used) {
                        budget-=used;sr=r[6];ip=cpu.pc();at=pc;
                        cost=100-s.m_icount;break;
                    }
                }
                if(word==0x9801 && ip==hw.delay)goto done;
                if(word==0x9803) {
                    if((ip==hw.divide || ip+41==hw.divide) && budget>=27 &&
                       r[5]<RAM-11 && (r[1]|r[2])<=0xffff) {
                        if constexpr(trace) {
                            U bp=r[5];
                            for(U j:{2u,3u,9u,10u,11u})load(bp+j);
                            for(U j:{2u,3u,11u})memo->write(bp+j);
                        }
                        // All iterations use the same five BP words. Their
                        // initial values and the three outputs were logged
                        // above. Avoid tracing the same inputs on every bit.
                        bool once=trace && memo->overflow;
                        budget-=divide_loop(r,mem+r[5],sr,s.m_sb,budget,once);
                        at=ip+26;
                        if(r[4]&0x8000) {ip+=27;cost=2;} else cost=4;
                        break;
                    }
                    if(ip-BOOT<PINNED/2-12 && code[ip-BOOT+1]==0xd806)goto done;
                }
                U addr=H(r[5]+(word&63));
                if(addr>=RAM)goto done;
                // Two forms of a banked pointer. The compiler swaps the
                // register halves for a two-word fetch. Fuse only loads
                // wholly within local RAM or the immutable program window.
                if(!trace && (word&0xffc0)==0x9800 &&
                   budget>=5 && ip-BOOT<PINNED/2-8) {
                    const H *q=code+(ip-BOOT);
                    if((q[1]&0xffc0)==0x9600) {
                        const bool extra=q[2]==0x090c && q[4]==0x1640;
                        const bool add=extra || ((q[2]&0xffc0)==0x0840 && q[3]==0x1640);
                        const U off=add?4+extra:2;
                        U hi_addr=H(r[5]+(q[1]&63));
                        if(hi_addr<RAM && budget>=off+3-extra && q[off]==0xf02b &&
                           ip+off!=draw.transfer && ip+off!=draw.stream_copy &&
                           ip+1!=hw.delay && ip+off+1!=hw.poll && ip+off+2!=hw.poll) {
                            U lo=mem[addr]+(extra?q[3]:add?q[2]&63:0),hi=mem[hi_addr]+(lo>>16);
                            U src=((hi&63)<<16)|H(lo);
                            if(H(lo)!=0xffff && (src<RAM-1 || src-BOOT<PINNED/2-1)) {
                                const H *field=src<RAM?mem+src:code+(src-BOOT);
                                U reg=q[off+1],last=q[off+2],n=off+3;
                                if(reg==0x96f4 && last==0x98e4) {
                                    r[3]=field[0];r[4]=field[1];
                                } else if(reg==0x92f4 && last==0x94e4) {
                                    r[1]=field[0];r[2]=field[1];r[3]=H(hi);r[4]=H(lo+1);
                                } else if(reg==0x98e4) {
                                    r[3]=H(hi);r[4]=field[0];--n;
                                } else n=0;
                                if(n) {
                                    if(add)sr=nzsc(sr,mem[hi_addr],0,hi);
                                    U v=reg==0x92f4?r[2]:r[4];
                                    sr=nz((sr&0x3ff)|((hi&63)<<10),v);
                                    ip+=n;at=ip-1;budget-=n-extra;cost=6;break;
                                }
                            }
                        }
                    }
                }
                // Load a pair of arguments before writing either one.
                // Both output addresses must be ordinary guest RAM.
                if(!trace && (word&0xffc0)==0x9400 && budget>=5 &&
                   ip-BOOT<PINNED/2-6 && addr+1<RAM && (word&63)<63) {
                    const H *q=code+(ip-BOOT);
                    // An alternate pointer pair addresses the second
                    // member of a descriptor. No hardware reads or writes.
                    if(q[1]==word+513 && (q[2]&0xffc0)==0x0440 && q[3]==0x1640 &&
                       q[4]==0xf02b && q[5]==0x96e2 && budget>=6) {
                        U low=mem[addr]+(q[2]&63),hi=mem[addr+1],high=hi+(low>>16);
                        U field=((high&63)<<16)|H(low);
                        if(field<RAM || field-BOOT<PINNED/2) {
                            r[2]=H(low);r[3]=field<RAM?mem[field]:code[field-BOOT];
                            sr=nz((nzsc(sr,hi,0,high)&0x3ff)|((high&63)<<10),r[3]);
                            at=ip+5;ip+=6;budget-=6;cost=6;break;
                        }
                    }
                    if(q[1]==word+513 && q[2]==0x0908 && q[4]==0xd4d4 && q[5]==0xd6c4) {
                        U sp=r[0],dst=sp+q[3];
                        if(sp<=65535 && dst<RAM-1) {
                            r[2]=mem[addr];r[3]=mem[addr+1];
                            mem[dst]=H(r[2]);mem[dst+1]=H(r[3]);
                            sr=nzsc(sr,sp,q[3],dst);r[4]=dst+1;
                            at=ip+5;ip+=6;budget-=5;cost=6;break;
                        }
                    }
                }
                // D-Ark often tests a stack word immediately before a
                // short branch. The load flags are fully replaced by CMP.
                if(!trace && (word&0xffc0)==0x9800 && budget>=3 &&
                   ip-BOOT<PINNED/2-3) {
                    const H *q=code+(ip-BOOT);
                    // Local copy runs read each source after the previous
                    // store. Preserve aliases, flags and the last loaded R4.
                    if((q[1]&0xffc0)==0xd800 && r[5]<RAM-63 && !draw.has_bp(ip+1)) {
                        H *bp=mem+r[5];
                        U v=mem[addr];
                        bp[q[1]&63]=H(v);
                        at=ip+1;ip+=2;budget-=2;
                        while(budget>=2 && ip-BOOT<PINNED/2-3) {
                            const H *pair=code+(ip-BOOT);
                            if((pair[0]&0xffc0)!=0x9800 || (pair[1]&0xffc0)!=0xd800 ||
                               pair[0]==0x9803 || ip==hw.delay || draw.has_bp(ip) ||
                               draw.has_bp(ip+1))break;
                            v=bp[pair[0]&63];bp[pair[1]&63]=H(v);
                            at=ip+1;ip+=2;budget-=2;
                        }
                        r[4]=v;sr=nz(sr,v);cost=6;break;
                    }
                    if(q[1]==0x4704 && (q[2]&0xf80)==0xe00 && q[2]<0xf000 && q[2]!=0xee41) {
                        U v=r[4]=mem[addr],rhs=v^65535,x=H(r[3]);
                        sr=nzsc(sr,x,rhs,x+rhs+1);
                        U br=q[2],off=br&63;
                        bool jump=taken(br>>12,sr);
                        at=ip+2;ip=(ip+3+(jump?((br&64)?-off:off):0))&0x3fffff;
                        budget-=3;cost=jump?4:2;break;
                    }
                    if(q[1]==0xd888 && r[0]<RAM && r[0]) {
                        // A stack push keeps the load flags intact.
                        U value=mem[addr];
                        mem[r[0]--]=H(value);
                        ip+=2;budget-=2;
                        // Read each next source only after the preceding push.
                        while(budget>=2 && ip-BOOT<PINNED/2-2 && r[0] && r[5]<RAM-63) {
                            const H *p=code+(ip-BOOT);
                            if((p[0]&0xffc0)!=0x9800 || p[1]!=0xd888 || p[0]==0x9803 ||
                               ip==hw.delay || draw.has_bp(ip))break;
                            value=mem[r[5]+(p[0]&63)];mem[r[0]--]=H(value);
                            ip+=2;budget-=2;
                        }
                        at=ip-1;r[4]=value;sr=nz(sr,value);cost=6;break;
                    }
                    if((q[1]&0xffc0)==0x4840 && (q[2]&0xf80)==0xe00 &&
                       q[2]<0xf000 && q[2]!=0xee41) {
                        U value=r[4]=mem[addr],rhs=65535u-(q[1]&63);
                        sr=nzsc(sr,value,rhs,value+rhs+1);
                        U br=q[2],off=br&63;
                        bool jump=taken(br>>12,sr);
                        at=ip+2;ip=(ip+3+(jump?((br&64)?-off:off):0))&0x3fffff;
                        budget-=3;cost=jump?4:2;break;
                    }
                }
                // BP load and a comparison against a full-word literal.
                if(!trace && (word&0xffc0)==0x9800 &&
                   budget>=3 && ip-BOOT<PINNED/2-4) {
                    const H *q=code+(ip-BOOT);
                    if(q[1]==0x490c && (q[3]&0xf80)==0xe00 && q[3]<0xf000 && q[3]!=0xee41) {
                        U x=r[4]=mem[addr],rhs=q[2]^65535;
                        sr=nzsc(sr,x,rhs,x+rhs+1);
                        U br=q[3],off=br&63;
                        bool jump=taken(br>>12,sr);
                        at=ip+3;ip=(ip+4+(jump?((br&64)?-off:off):0))&0x3fffff;
                        budget-=3;cost=jump?4:2;break;
                    }
                }
                // Common 32-bit stack load. ADD and ADC can also be
                // consumed here, including a two-word immediate. Only
                // use a following DS load if it stays on a local mapping.
                if(!trace && (word&0xffc0)==0x9600 && (word&63)!=63 && addr+1<RAM &&
                   ip-BOOT<PINNED/2-8 && budget>=2) {
                    const H *q=code+(ip-BOOT);
                    if(q[1]==word+513 && ip+1!=hw.delay && !(q[1]==0x9803 && q[2]==0xd806)) {
                        U lo=mem[addr],hi=mem[addr+1];
                        U extra=q[2]==0x070b;
                        if(((q[2]&0xffc0)==0x0640 || extra) &&
                           q[3+extra]==0x1840 && budget>=4) {
                            U sum=lo+(extra?q[3]:q[2]&63);
                            U high=hi+(sum>>16);
                            sr=nzsc(sr,hi,0,high);
                            r[3]=H(sum);r[4]=H(high);
                            U field=((high&63)<<16)|H(sum);
                            U n=4+extra;
                            // Outgoing pointer argument. Both halves are already
                            // latched, so an overlap with the input pair is valid.
                            if(q[n]==0x0508 && budget>=7 && ip-BOOT<PINNED/2-9 &&
                               q[n+2]==0xd6d2 && q[n+3]==0xd8c2 && r[0]<RAM &&
                               r[0]+q[n+1]<RAM-1) {
                                U dst=r[0]+q[n+1];
                                sr=nzsc(sr,r[0],q[n+1],dst);
                                mem[dst]=H(sum);mem[dst+1]=H(high);r[2]=dst+1;
                                at=ip+n+3;ip+=n+4;budget-=7;cost=6;break;
                            }
                            if(q[n]==0xf02c && (q[n+1]==0x94f3 || q[n+1]==0x98f3) &&
                               (q[n+2]==0x96e3 || (q[n+1]==0x94f3 && q[n+2]==0x98e3)) &&
                               budget>=7 && (field<RAM-1 || field-BOOT<PINNED/2-1) &&
                               H(sum)!=65535 && ip+n!=draw.transfer) {
                                const H *pair=field<RAM?mem+field:code+(field-BOOT);
                                r[(q[n+1]>>9)&7]=pair[0];r[3]++;
                                r[(q[n+2]>>9)&7]=pair[1];
                                sr=nz((sr&0x3ff)|((high&63)<<10),pair[1]);
                                n+=3;cost=6;
                            } else if(q[n]==0xf02c && (q[n+1]&0xffef)==0x98e3 &&
                               budget>=6 && (field<RAM || field-BOOT<PINNED/2) &&
                               (!(q[n+1]&16) || H(sum)!=65535)) {
                                r[3]+=(q[n+1]>>4)&1;
                                r[4]=field<RAM?mem[field]:code[field-BOOT];
                                sr=nz((sr&0x3ff)|((high&63)<<10),r[4]);
                                n+=2;cost=6;
                                // Preserve the low half on the stack, then
                                // test the adjacent high half. Read it after
                                // the store in case the addresses alias.
                                if(q[n-1]==0x98f3 && budget>=8 && ip-BOOT<PINNED/2-9 &&
                                   (q[n]&0xffc0)==0xd800 && q[n+1]==0x98e3 &&
                                   r[5]<RAM-63 && !draw.has_bp(ip+n) &&
                                   (field<RAM-1 || field-BOOT<PINNED/2-1)) {
                                    mem[r[5]+(q[n]&63)]=H(r[4]);
                                    r[4]=field<RAM?mem[field+1]:code[field+1-BOOT];
                                    sr=nz(sr,r[4]);n+=2;
                                }
                            } else if(q[n]==0xf02c && field<RAM && budget>=6 &&
                                      (q[n+1]==0xd2e3 || q[n+1]==0xd4e3)) {
                                mem[field]=H(r[(q[n+1]>>9)&7]);sr&=0x3ff;
                                n+=2;cost=6;
                            } else cost=2;
                            // The second immediate word shares the ADD slot.
                            ip+=n;at=ip-1;budget-=n-extra;break;
                        }
                        if(q[2]==0xf02c && q[3]==0x98e3 && budget>=4 &&
                           ip+2!=draw.transfer) {
                            U field=((hi&63)<<16)|lo;
                            if(field<RAM || field-BOOT<PINNED/2) {
                                r[3]=lo;r[4]=field<RAM?mem[field]:code[field-BOOT];
                                sr=nz((sr&0x3ff)|((hi&63)<<10),r[4]);
                                at=ip+3;ip+=4;budget-=4;cost=6;break;
                            }
                        }
                        r[3]=lo;r[4]=hi;sr=nz(sr,hi);
                        ip+=2;at=ip-1;budget-=2;cost=6;break;
                    }
                }
                if(!trace && (word&0xffc0)==0xd600 && budget>=2 && addr+1<RAM &&
                   ip-BOOT<PINNED/2-2 && (word&63)!=63 && code[ip-BOOT+1]==word+513) {
                    // Pair of adjacent 16-bit stores. Never use an
                    // unaligned host word, even for an odd guest address.
                    mem[addr]=H(r[3]);mem[addr+1]=H(r[4]);
                    at=ip+1;ip+=2;budget-=2;cost=6;break;
                }
                if(word&0x4000)store(addr,H(r[dest]));
                else {
                    U v=load(addr);r[dest]=v;sr=nz(sr,v);
                }
                at=ip++;cost=6;
                if(!--budget || ip-BOOT>=PINNED/2-1)goto done;
                word=code[ip-BOOT];
                if((word&0xb1c0)!=0x9000 || (word&0xc00)==0xc00)break;
            }
            continue;
        } else if(a==7 && mode<2 && f<15) {
            if(op==0xee41) break;
            bool jump=taken(f,sr);
            if(jump) next=(next+(mode?-k:k))&0x3fffff;
            cost=jump?4:2;
        } else if((op&0xf1c0)==0x0040 && a<6) {
            if(!trace && op==0x0044 && ip==draw.countdown && !audio_sp) {
                U used=next_channel(r,sr,s.m_sb,ip,at,cost,budget);
                if(used){budget-=used;continue;}
            }
            if(!trace && op==0x0043 && ip==draw.group && budget>=159) {
                unsigned slots=setup_group(r,mem,sr,s.m_sb,code+(ip-BOOT));
                if(slots) {
                    budget-=slots;at=ip+168;ip+=169;cost=6;
                    continue;
                }
            }
            // Restore the caller directly after discarding local words.
            // The popped status replaces every arithmetic flag.
            if(!trace && !a && budget>=2 && ip-BOOT<PINNED/2-2 &&
               code[ip-BOOT+1]==0x9898) {
                U sp=H(r[0]+k);
                if(sp<RAM-3) {
                    r[5]=mem[sp+1];sr=mem[sp+2];at=ip+1;
                    ip=((sr&63)<<16)|mem[sp+3];r[0]=sp+3;
                    cost=10;budget-=2;continue;
                }
            }
            // A common call site parks its return pair in adjacent
            // locals. Only SP adjustment changes flags.
            if(!trace && !a && budget>=3 && ip-BOOT<PINNED/2-3 &&
               r[5]<RAM-63) {
                const H *q=code+(ip-BOOT);
                if((q[1]&0xffc0)==0xd200 && (q[1]&63)<63 && q[2]==q[1]+513 &&
                   !draw.has_bp(ip+1) && !draw.has_bp(ip+2)) {
                    U sp=H(r[0]),dst=r[5]+(q[1]&63);
                    sr=nzsc(sr,sp,k,sp+k);r[0]=H(sp+k);
                    mem[dst]=H(r[1]);mem[dst+1]=H(r[2]);
                    at=ip+2;ip+=3;budget-=3;cost=6;continue;
                }
            }
            // ADD low,#offset / ADC high,#0 constructs far pointers.
            // The low word's flags are dead except for the carry.
            U low=H(r[a]),sum=low+k;
            r[a]=H(sum);cost=2;
            if(a<5 && budget>=2 && ip-BOOT<PINNED/2-2 &&
               code[ip-BOOT+1]==(0x1240+(a<<9))) {
                U high=H(r[a+1]),v=high+(sum>>16);
                r[a+1]=H(v);sr=nzsc(sr,high,0,v);
                ++executed;++next;--budget;
            } else sr=nzsc(sr,low,k,sum);
        } else if((op&0xfff8)==0xf028 && b<6) {
            // Copy only complete iterations of the verified banked
            // transfer loop. The normal bus handles wraps and MMIO.
            if(!trace && (ip==draw.transfer || ip==draw.stream_copy) && budget>=7 && r[1] && r[1]<RAM &&
               r[2] && r[2]<=65535 && r[3]<65535) {
                U src=((r[4]&63)<<16)|r[3];
                U count=std::min<U>({r[2],U(budget/7),RAM-r[1],65535u-r[3],
                                     BLOCK/2-(src&(BLOCK/2-1))});
                const H *words=rom_run(src,count);
                if(words) {
                    memcpy(mem+r[1],words,count*2);
                    r[1]+=count;r[2]-=count;r[3]+=count;r[5]=words[count-1];
                    sr=nzsc((sr&0x3ff)|((r[4]&63)<<10),r[2]+1,0xfffe,r[2]+0x10000);
                    budget-=7*count;at=ip+18;cost=r[2]?4:2;
                    if(!r[2])ip+=19;
                    continue;
                }
            }
            sr=(sr&0x3ff)|((r[b]&63)<<10);cost=0;
            // Paired field stores. Do not fold peripheral writes, flash
            // writes or the end of a data segment.
            if(!trace && op==0xf02c && budget>=2 &&
               ip-BOOT<PINNED/2-3 && r[3]<RAM && !(sr&0xfc00)) {
                const H *q=code+(ip-BOOT);
                U j=r[3];
                if(q[1]==0xd4e3) {
                    mem[j]=H(r[2]);cost=6;budget-=2;at=ip+1;ip+=2;continue;
                }
                if(budget>=3 && q[1]==0xd2f3 && q[2]==0xd4e3 && j<RAM-1) {
                    mem[j]=H(r[1]);mem[j+1]=H(r[2]);r[3]=j+1;
                    cost=6;budget-=3;at=ip+2;ip+=3;continue;
                }
            }
            // Load adjacent descriptor fields through the same bank.
            // The first postincrement must stay inside this segment.
            if(!trace && op==0xf02c && budget>=3 && ip-BOOT<PINNED/2-3 &&
               code[ip-BOOT+1]==0x94f3 && H(r[3])!=65535) {
                U last=code[ip-BOOT+2],src=((sr&0xfc00)<<6)|r[3];
                if((last==0x98e3 || last==0x96e3) &&
                   (src<RAM-1 || src-BOOT<PINNED/2-1)) {
                    const H *field=src<RAM?mem+src:code+(src-BOOT);
                    r[2]=field[0];r[3]=H(src+1);
                    r[last==0x98e3?4:3]=field[1];sr=nz(sr,field[1]);
                    at=ip+2;ip+=3;cost=6;budget-=3;continue;
                }
            }
            // DS setup followed by a load, optionally postincrementing.
            // Leave I/O, page faults and segment wrap to the normal bus.
            U read=code[ip-BOOT+1],dst=(read>>9)&7,src=read&7;
            if((read&0xf1e8)==0x90e0 && src<6 && dst<6 && budget>=2 &&
               ip-BOOT<PINNED/2-2 && (read!=0x98e4 || ip+1!=hw.poll)) {
                U addr=((sr&0xfc00)<<6)|r[src];
                if((addr<RAM || addr-BOOT<PINNED/2 || (!trace && addr>=BOOT && addr<0x400000)) &&
                   (!(read&16) || H(addr)!=0xffff)) {
                    U v=addr<RAM?load(addr):addr-BOOT<PINNED/2?code[addr-BOOT]:read16(addr);
                    if(read&16)r[src]=H(addr+1);
                    r[dst]=v;sr=nz(sr,v);cost=6;
                    ++executed;++next;--budget;
                }
            }
        } else if(op==0xda88 && budget>=3 && ip-BOOT<PINNED/2-4 &&
                  r[0]<RAM && r[0]>=1) {
enter_function:
            if(!trace && realtime && budget<900) {
                if(budget<96 || ip==draw.point || ip==draw.offset || ip==draw.resize ||
                   ip==draw.ratio || ip==draw.small || ip==draw.wide) {
                    unspent=budget;goto done;
                }
            }
            if(draw.special_entry(ip)) {
                if(!trace && budget>=39 && !audio_sp &&
                   (ip==draw.begin[0] || ip==draw.begin[1] || ip==draw.begin[2] || ip==draw.begin[3])) {
                    U used=ark_begin(r,mem,sr,s.m_sb,code,ip,at,cost,budget);
                    if(used){budget-=used;continue;}
                }
                if(ip==draw.ratio && budget>=68 && !audio_sp && r[0]>=17 && r[0]<RAM-6) {
                    // A cache miss inside a matrix calculation used to fall
                    // back to interpreting every step of the nested divide.
                    // Capture inputs before signed normalization mutates them.
                    const U base=r[0];
                    bool neg_a=false,neg_b=false;
                    if constexpr(trace) {
                        for(U j=1;j<=6;++j)load(base+j);
                        neg_a=mem[base+4]>>15;neg_b=mem[base+6]>>15;
                    }
                    unsigned used=ark_ratio(r,mem,sr,s.m_sb,budget,ip);
                    if(used) {
                        if constexpr(trace) {
                            // Only the long path leaves the shift counter at
                            // -1. The two paths have different stack footprints.
                            for(U j=0;j<=(r[4]==0xffff?13u:10u);++j)memo->write(base-j);
                            if(neg_a){memo->write(base+3);memo->write(base+4);}
                            if(neg_b){memo->write(base+5);memo->write(base+6);}
                        }
                        H *sp=mem+base;sr=sp[1];at=ip+158;
                        ip=((sr&63)<<16)|sp[2];r[0]+=2;
                        cost=8;budget-=used;
                        if constexpr(trace)if(r[0]>entry_sp || memo->overflow)break;
                        continue;
                    }
                }
                // PUSH BP, optional SUB SP,#locals, ADD BP,SP,#1. Keep
                // even the flags and final PC for a slice ending here.
                if(!trace && ip==draw.cell && budget>=47 && cell_address(r,mem,sr,s.m_sb)) {
                    at=ip+48;ip=((sr&63)<<16)|mem[r[0]];
                    cost=10;budget-=47;continue;
                }
                if(!trace && (ip==draw.point || ip==draw.resize || ip==draw.offset) &&
                   hw.mul64 && hw.shift64 && budget>=681 && !audio_sp) {
                    unsigned slots=affine(r,mem,ip,s.m_sb);
                    if(slots) {
                        H *bp=mem+r[0];sr=bp[1];at=ip+(ip==draw.point?249:ip==draw.resize?205:231);
                        ip=((sr&63)<<16)|bp[2];r[0]+=2;
                        cost=10;budget-=slots;continue;
                    }
                }
                if(ip==draw.norm && budget>=18 && r[0]<RAM-4 && r[0]+2!=audio_sp) {
                    if constexpr(trace) {
                        // Return flags, return PC, both limbs and saved BP.
                        for(U j=1;j<=4;j++)load(r[0]+j);
                        memo->write(r[0]);
                    }
                    H *bp=mem+r[0];
                    budget-=normalise(r,bp);
                    sr=bp[1];at=ip+19;ip=((sr&63)<<16)|bp[2];r[0]+=2;
                    cost=8;
                    if constexpr(trace)if(r[0]>entry_sp || memo->overflow)break;
                    continue;
                }
                if(!trace && ip==draw.mul && budget>=17 && r[0]<RAM-6 && r[0]+2!=audio_sp) {
                    H *bp=mem+r[0];
                    *bp=r[5];
                    U low=U(bp[3])*bp[5];
                    U cross=U(int16_t(bp[4]))*U(int16_t(bp[5]));
                    r[1]=H(low);r[2]=H((low>>16)+cross+U(bp[3])*bp[6]);
                    r[3]=H(cross);r[4]=cross>>16;
                    sr=bp[1];at=ip+17;ip=((sr&63)<<16)|bp[2];r[0]+=2;
                    cost=8;budget-=17;continue;
                }
                if(!trace && (ip==draw.small || ip==draw.wide) && budget>=144) {
                    bool wide=ip==draw.wide;
                    unsigned slots=constant_channel(r,mem,code,ip,wide,s.m_sb);
                    if(slots) {
                        H *bp=mem+r[0];sr=bp[1];at=ip+(wide?138:139);
                        ip=((sr&63)<<16)|bp[2];r[0]+=2;
                        cost=10;budget-=slots;continue;
                    }
                }
                if((ip==hw.shift64 || ip==hw.mul64) && budget>=71 && r[0]>=5 && r[0]<RAM-10) {
                    if constexpr(trace) {
                        U base=r[0]-4;
                        for(U j=5;j<=(ip==hw.mul64?14u:11u);j++)load(base+j);
                        memo->write(base+4);
                        if(ip==hw.mul64) {
                            for(U j=0;j<4;j++)memo->write(base+j);
                        } else {
                            memo->write(base+3);
                            for(U j=7;j<11;j++)memo->write(base+j);
                        }
                    }
                    H *bp=mem+r[0]-4;
                    bp[4]=H(r[5]);
                    if(ip==hw.mul64) {budget-=product64(r,bp);at=ip+76;}
                    else {budget-=arithmetic_shift64(r,bp);at=ip+57;}
                    sr=bp[5];ip=((sr&63)<<16)|bp[6];r[0]+=2;
                    cost=8;
                    if constexpr(trace) {
                        if(r[0]>entry_sp || memo->overflow)break;
                    }
                    continue;
                }
                if(!trace && budget>=37 && r[0]<RAM-7 && !audio_sp) {
                    H *sp=mem+r[0];
                    U used=0;
                    if(ip==draw.shl64) {
                        used=logical_shift64(r,sp,s.m_sb);at=ip+56;cost=8;
                    } else if(ip==draw.norm64) {
                        used=normalise64(r,sp);at=ip+37;cost=8;
                    } else if(draw.imu && (ip==draw.sensor || ip==draw.sensor+104)) {
                        used=imu_transfer(ip,r,budget);
                        if(used){at=ip+(ip==draw.sensor?103:121);cost=10;}
                    }
                    if(used) {
                        sr=sp[1];ip=((sr&63)<<16)|sp[2];r[0]+=2;
                        budget-=used;continue;
                    }
                }
            }
            const H *p=code+(ip-BOOT);
            U sub=(p[1]&0xffc0)==0x2040;
            if(p[1+sub]==0x0b08 && p[2+sub]==1) {
                U sp=H(r[0]-1-(sub?(p[1]&63):0));
                store(r[0],H(r[5]));r[0]=sp;r[5]=H(sp+1);
                sr=nzsc(sr,sp,1,sp+1);
                executed=ip+1+sub;next=executed+2;cost=4;budget-=1+sub;
            } else {store(r[0]--,H(r[5]));cost=6;}
        } else if(f<=13 && mode!=2 && a<6 && f!=5 && f!=7) {
            U x=H(r[a]),y,addr=0;
            if(!trace && budget>=2 && ip-BOOT<PINNED/2-4) {
                const H *q=code+(ip-BOOT);
                // The compiler clears a 32-bit local through R3 and R4.
                // The paired stores leave the zero flag from the loads.
                if(op==0x9640 && budget>=4 && q[1]==0x9840 &&
                   (q[2]&0xffc0)==0xd600 && (q[2]&63)!=63 && q[3]==q[2]+513 &&
                   r[5]<RAM-63 && !draw.has_bp(ip+2) && !draw.has_bp(ip+3)) {
                    U dst=r[5]+(q[2]&63);
                    mem[dst]=mem[dst+1]=0;r[3]=r[4]=0;sr=nz(sr,0);
                    at=ip+3;ip+=4;cost=6;budget-=4;continue;
                }
                if(op==0x9840 && ip==draw.frame_word && budget>=50 &&
                   animation_word(r,sr)) {
                    at=ip+52;ip+=53;budget-=50;cost=6;continue;
                }
                // Scale a 32-bit word index and add a banked pointer.
                // The unSP shift buffer preserves the last four bits.
                if(op==0xc55a && budget>=5 && ip-BOOT<PINNED/2-5 &&
                   q[1]==0x9381 && q[2]==0x9542 &&
                   ((q[3]==0x0702 && q[4]==0x1901) ||
                    (q[3]==0x0902 && q[4]==0x1701)) && (r[1]|r[2])<=65535) {
                    U lo=(q[3]>>9)&7,hi=lo^7;
                    s.m_sb=((r[2]>>10)&12)|((r[1]>>14)&2)|(r[2]>>15);
                    r[1]=H((r[1]<<1)|(r[2]>>15));r[2]=H(r[2]<<1);
                    U sum=H(r[lo])+r[2],high=H(r[hi])+r[1]+(sum>>16);
                    sr=nzsc(sr,H(r[hi]),r[1],high);
                    r[lo]=H(sum);r[hi]=H(high);
                    at=ip+4;ip+=5;budget-=5;cost=3;continue;
                }
                // Immediate value and its stack destination.
                if((op&0xffc0)==0x9840 && (q[1]&0xffc0)==0xd800 &&
                   r[5]<RAM-63 && !draw.has_bp(ip+1)) {
                    r[4]=k;mem[r[5]+(q[1]&63)]=H(k);sr=nz(sr,k);
                    at=ip+1;ip+=2;cost=6;budget-=2;continue;
                }
                // Pass a word or pair at an offset from SP. The add
                // still sets the status and the stores retain their order.
                if(op==0x0908 && r[0]<RAM && r[0]+q[1]<RAM) {
                    U dst=r[0]+q[1];
                    if(q[2]==0xd6c4 || (budget>=3 && q[2]==0xd4d4 &&
                                        q[3]==0xd6c4 && dst<RAM-1)) {
                        sr=nzsc(sr,r[0],q[1],dst);
                        if(q[2]==0xd4d4) {mem[dst++]=H(r[2]);--budget;++ip;}
                        mem[dst]=H(r[3]);r[4]=dst;
                        cost=6;at=ip+2;ip+=3;budget-=2;continue;
                    }
                }
                // Test a bit field in a control word, then branch using
                // the flags set by the comparison against zero.
                if((op&0xffc0)==0xb840 && budget>=3 && q[1]==0x4840 &&
                   (q[2]&0xf80)==0xe00 && q[2]<0xf000 && q[2]!=0xee41) {
                    U v=r[4]=x&k;
                    sr=nzsc(sr,v,0xffff,v+0x10000);
                    U br=q[2],off=br&63;
                    bool jump=taken(br>>12,sr);
                    at=ip+2;ip=(ip+3+(jump?((br&64)?-off:off):0))&0x3fffff;
                    budget-=3;cost=jump?4:2;continue;
                }
                // A temporary BP extension is paired with its exact
                // inverse. Verify both words and avoid wrap at either end.
                // Convert a signed menu coordinate into the fixed-point
                // argument of the guest transform. Stop before the CALL.
                if(op==0x0b0d && (ip==draw.menu_args[0] || ip==draw.menu_args[1]) &&
                   budget>=26 && r[5]<RAM-97 && r[0]>0 && r[0]+5==r[5]) {
                    const U ptr=mem[r[5]+96],sp=r[0];
                    if(ptr && !mem[r[5]+97] && ptr+117<sp) {
                        H v=mem[ptr+(ip==draw.menu_args[0]?63:48)];
                        mem[sp+1]=H(ptr+117);mem[sp+2]=0;
                        r[2]=mem[sp+3]=H(v<<8);r[3]=mem[sp+4]=H(int16_t(v)>>8);
                        s.m_sb=v&0x8000?15:0;
                        r[4]=sp+4;sr=nzsc(sr&0x3ff,sp,3,sp+3);
                        at=ip+30;ip+=31;budget-=26;cost=6;continue;
                    }
                }
                // D-3 menu writes a pair through a far pointer just
                // beyond the normal BP window. Preserve the segment,
                // the postincrement, and the flags from the high ADD.
                if(op==0x0b0d && budget>=9 && ip-BOOT<PINNED/2-12 &&
                   q[2]==0x9800 && q[3]==0x9601 && q[4]==0x2b0d &&
                   q[5]==q[1] && q[6]==0x090c && q[8]==0x1640 &&
                   q[9]==0xf02b && q[10]==0xd2f4 && q[11]==0xd4e4 &&
                   r[5]<RAM && r[5]+q[1]<RAM-1 && ip+2!=hw.delay) {
                    const H *pair=mem+r[5]+q[1];
                    U sum=pair[0]+q[7],high=pair[1]+(sum>>16);
                    U dst=((high&63)<<16)|H(sum);
                    if(dst<RAM-1) {
                        sr=(nzsc(sr,pair[1],0,high)&0x3ff)|((high&63)<<10);
                        r[3]=H(high);r[4]=dst+1;
                        mem[dst]=H(r[1]);mem[dst+1]=H(r[2]);
                        at=ip+11;ip+=12;budget-=9;cost=6;continue;
                    }
                }
                // Local variables outside the six-bit BP range. Fuse a
                // temporary extension, a load or store, and its inverse.
                // The subtraction replaces all arithmetic flags. Only
                // R1..R4 can be addressed, never SP or the temporary BP.
                if(op==0x0b0d && budget>=3 && ip-BOOT<PINNED/2-6 &&
                   q[3]==0x2b0d && q[4]==q[1] && (q[2]&0xb1c0)==0x9000 &&
                   r[5]<RAM && r[5]+q[1]+(q[2]&63)<RAM &&
                   ip+2!=hw.delay && !draw.has_bp(ip+2)) {
                    U index=r[5]+q[1],regno=(q[2]>>9)&7;
                    if(regno>=1 && regno<=4) {
                        H &word=mem[index+(q[2]&63)];
                        if(q[2]&0x4000)word=H(r[regno]);else r[regno]=word;
                        sr=nzsc(sr,index,q[1]^65535,r[5]+0x10000);
                        at=ip+3;ip+=5;budget-=3;cost=4;
                        // The selector often branches on the loaded word.
                        if(regno==4 && q[5]==0x4840 && budget>=2 &&
                           ip-BOOT<PINNED/2-2 && (q[6]&0xf80)==0xe00 &&
                           q[6]<0xf000 && q[6]!=0xee41) {
                            U v=H(r[4]),br=q[6],off=br&63;
                            sr=nzsc(sr,v,65535,v+65536);
                            bool jump=taken(br>>12,sr);
                            at=ip+1;ip=(ip+2+(jump?((br&64)?-off:off):0))&0x3fffff;
                            budget-=2;cost=jump?4:2;
                        }
                        continue;
                    }
                }
                if(op==0x0b0d && budget>=4 && ip-BOOT<PINNED/2-6 &&
                   q[2]==0x9600 && q[3]==0x9801 && q[4]==0x2b0d &&
                   q[5]==q[1] && r[5]<RAM && r[5]+q[1]<RAM-1 &&
                   ip+3!=hw.delay && ip+2!=draw.channels[0]) {
                    U index=r[5]+q[1];
                    r[3]=mem[index];r[4]=mem[index+1];
                    sr=nzsc(sr,index,q[1]^65535,r[5]+0x10000);
                    at=ip+4;ip+=6;budget-=4;cost=4;
                    if(budget>=4 && ip-BOOT<PINNED/2-4 && (q[6]&0xffc0)==0x0640 &&
                       q[7]==0x1840 && q[8]==0xf02c && q[9]==0x98e3 && ip+2!=draw.transfer) {
                        U sum=r[3]+(q[6]&63),hi=r[4]+(sum>>16),field=((hi&63)<<16)|H(sum);
                        if(field<RAM || field-BOOT<PINNED/2) {
                            sr=(nzsc(sr,r[4],0,hi)&0x3ff)|((hi&63)<<10);
                            r[3]=H(sum);r[4]=field<RAM?mem[field]:code[field-BOOT];
                            sr=nz(sr,r[4]);at=ip+3;ip+=4;budget-=4;cost=6;
                        }
                    }
                    continue;
                }
            }
            if(!trace && (op&0xf1f8)==0x9138 && b<6 && r[b]<=65535 && budget>=4 &&
               ip-BOOT<PINNED/2-4) {
                // Four ASR #4 operations form a sign-extension word.
                // A following rotate can read the high nibble of the input.
                const H *q=code+(ip-BOOT);
                H step=H((op&0xfff8)|a);
                if(q[1]==step && q[2]==step && q[3]==step) {
                    U v=H(r[b]);s.m_sb=v>>12;
                    r[a]=v&0x8000?0xffff:0;sr=nz(sr,r[a]);
                    at=ip+3;ip+=4;budget-=4;cost=3;continue;
                }
            }
            if(mode==1) {
                if(op==0x4240 && ip==draw.scale && budget>=46) {
                    if constexpr(trace) {
                        U bp=r[5];
                        if(bp>=2 && bp<RAM-17 && r[0]+1==bp) {
                            load(bp+1);
                            for(U j=3;j<=6;j++)load(bp+j);
                            for(U j=10;j<=17;j++)load(bp+j);
                        }
                    }
                    unsigned slots=scale_steps(r,mem,sr,budget);
                    if(slots) {
                        if constexpr(trace) {
                            U bp=r[5];
                            memo->write(bp-1);
                            for(U j=1;j<=6;j++)memo->write(bp+j);
                            for(U j=10;j<=13;j++)memo->write(bp+j);
                        }
                        budget-=slots;
                        if(mem[r[5]+1]==56) {at=ip+53;ip+=57;cost=4;}
                        else {at=ip+55;cost=5;}
                        continue;
                    }
                }
                if(f==13) break;
                y=k;cost=2;
                if(f==4 && budget>=2 && ip-BOOT<PINNED/2-2) {
                    U br=code[ip-BOOT+1];
                    if((br&0xf80)==0xe00 && br<0xf000 && br!=0xee41) {
                        // CMP #imm + short conditional jump.
                        sr=nzsc(sr,x,k^0xffff,x+(k^0xffff)+1);
                        bool jump=taken(br>>12,sr);
                        U off=br&63;
                        at=ip+1;
                        ip=(ip+2+(jump?((br&64)?-off:off):0))&0x3fffff;
                        cost=jump?4:2;budget-=2;
                        continue;
                    }
                }
            } else if(mode==0) {
                addr=H(r[5]+k);
                if(addr>=RAM) break;
                y=load(addr);cost=6;
            } else if(mode==3 && b<6 && (n&3)!=3) {
                if(op==0x98e4 && ip==hw.poll) break;
                if(!trace && op==0x98f2 && budget>=4 && ip-BOOT<PINNED/2-4 &&
                   code[ip-BOOT+1]==0xd8d1 && code[ip-BOOT+2]==0x2641 &&
                   code[ip-BOOT+3]==0x4e44 && r[1] && r[1]<RAM && r[2]<65535 &&
                   r[3] && r[3]<=65535) {
                    U count=std::min<U>({r[3],budget/4,RAM-r[1],65535-r[2]});
                    U src=r[2]|((sr&0xfc00)<<6);
                    count=std::min(count,BLOCK/2-(src&(BLOCK/2-1)));
                    if(const H *in=rom_run(src,count)) {
                        memcpy(mem+r[1],in,count*sizeof(H));
                        r[4]=in[count-1];r[1]+=count;r[2]+=count;r[3]-=count;
                        sr=nzsc(sr,r[3]+1,65534,r[3]+65536);
                        budget-=4*count;at=ip+3;cost=r[3]?4:2;
                        if(!r[3])ip+=4;
                        continue;
                    }
                }
                // Four-instruction forward copy in the object builder.
                // Charge every guest branch; preserve overlapping copies.
                if(!trace && op==0x98d1 && budget>=4 && ip-BOOT<PINNED/2-4 &&
                   code[ip-BOOT+1]==0xd8d2 && code[ip-BOOT+2]==0x4303 &&
                   code[ip-BOOT+3]==0x4e44 && r[1] && r[2] && r[1]<r[3] &&
                   r[3]<=RAM && r[2]<RAM) {
                    U count=std::min<U>({r[3]-r[1],RAM-r[2],U(budget/4)});
                    H *to=mem+r[2],*from=mem+r[1];
                    for(U j=0;j<count;j++)to[j]=from[j];
                    r[4]=to[count-1];r[1]+=count;r[2]+=count;
                    U rhs=r[3]^65535;
                    sr=nzsc(sr,r[1],rhs,r[1]+rhs+1);
                    budget-=4*count;at=ip+3;cost=r[1]==r[3]?2:4;
                    if(r[1]==r[3])ip+=4;
                    continue;
                }
                addr=r[b]|((n&4)?((sr&0xfc00)<<6):0);
                if(addr<RAM) y=f==13?0:load(addr);
                else if(addr-BOOT<PINNED/2 && f!=13)y=code[addr-BOOT];
                else if(!trace && addr>=BOOT && addr<0x400000 && f==9 && !(n&3))
                    y=read16(addr);
                else break;
                if(n&3) {
                    U update=(n&3)==1?-1:1;
                    if((n&4) && !H(addr+(update==1)))break; // segment wrap
                    r[b]=H(addr+update);
                }
                cost=6;
            } else if(mode==4 && (n==2 || n==3) && b<6) {
                if(!trace && op==0x9713 && ip==draw.fifo && budget>=18) {
                    U used=ark_fifo(r,mem,sr,ip,at,cost,budget);
                    if(used){budget-=used;continue;}
                }
                addr=code[ip-BOOT+1];
                if(n==3 && f!=13)break;
                if(addr<RAM)y=f==13?0:load(addr);
                else if(addr>=BOOT && f!=13)y=code[addr-BOOT];
                else break;
                x=H(r[b]);next++;cost=7;
            } else if(f==13 || b>=6) break;
            else if(mode==4 && n<=1) {
                if(n) {x=H(r[b]);y=code[ip-BOOT+1];next++;cost=4;}
                else {y=H(r[b]);cost=3;}
            } else if(mode==5 || mode==6 || (mode==4 && n>=4)) {
                U v=(s.m_sb<<16)|r[b];
                if(mode!=5 || (n&4)) {
                    v=((mode==6?v:r[b])<<4)|s.m_sb;
                    if(mode==4 && (v&0x80000)) v|=0xf00000;
                    if(n&4) {v>>=n-3;s.m_sb=v&15;}
                    else {v<<=n+1;s.m_sb=(v>>20)&15;}
                    y=H(v>>4);
                } else {
                    v<<=n+1;s.m_sb=(v>>16)&15;y=H(v);
                }
                cost=3;
            } else break;
            if(f<=4) {
                if(f>=2)y^=0xffff;
                U v=x+y+((f&1)?((sr>>6)&1):U(f>=2));
                sr=nzsc(sr,x,y,v);
                if(f!=4)r[a]=H(v);
            } else if(f==13) store(addr,x);
            else {
                U v=f==9?y:f==6?-y:f==8?x^y:f==10?x|y:x&y;
                sr=nz(sr,v);
                if(f!=12) r[a]=H(v);
            }
        } else if((op&0xffc0)==0xf040) {
            U sp=r[0];
            if(sp>=RAM || sp<2) break;
            if(!trace && realtime) {
                // Re-enter on the CALL itself, before changing its arguments.
                if(burst && !--burst) {unspent=budget;++pace.limited;goto done;}
                if(ip==pace.measure || ip==pace.measure+14)frame_call(ip,r);
            }
            if(!trace && realtime && budget<2900 && memo) {
                U dest=(k<<16)|code[ip-BOOT+1];
                if(candidates[dest&255]==(dest>>8) && dest>=BOOT &&
                   (budget<1600 || (pace.verified && dest==pace.long_call))) {unspent=budget;goto done;}
            }
            next++;
            store(sp,H(next));store(sp-1,(sr&0xffc0)|(next>>16));
            r[0]=sp-2;next=(k<<16)|code[ip-BOOT+1];cost=9;
            if(!trace) {
                if(memo && budget>180 && candidates[next&255]==(next>>8) && next>=BOOT) {
                    U used=reuse(next,sr,budget-1);
                    if(used) {
                        budget-=used;
                        sr=r[6];next=cpu.pc();executed=pc;cost=100-s.m_icount;
                    }
                } else if(budget>=4 && sp>=3 && next-BOOT<PINNED/2-4 &&
                          code[next-BOOT]==0xda88 && !draw.fast_site(next)) {
                    // CALL followed by PUSH BP. The return address and SP
                    // are already committed. Use the same entry checks as
                    // a new worker turn, including short-slice deferral.
                    --budget;at=ip;ip=executed=next;++next;
                    goto enter_function;
                }
            }
        } else if(op==0x9898) {
            U sp=r[0];
            if(sp>=RAM-3) break;
            r[5]=load(sp+1);sr=load(sp+2);next=((sr&63)<<16)|load(sp+3);
            r[0]=sp+3;cost=10;
        } else if(op==0x9a90) {
            U sp=r[0];
            if(sp>=RAM-2) break;
            sr=load(sp+1);next=((sr&63)<<16)|load(sp+2);r[0]=sp+2;cost=8;
            if(sp+2==audio_sp) {at=ip;ip=next;--budget;break;}
        } else if((op&0xffc0)==0xfe80) {
            next=(k<<16)|code[ip-BOOT+1];cost=5;
        } else if((op&0xffc0)==0xfe00) {
            if(!trace && ip==draw.turn_init && budget>=21 && r[5]>code[ip-BOOT+2] && r[5]<RAM-19) {
                H *p=mem+r[5];
                U i=mem[code[ip-BOOT+2]],objects=code[ip-BOOT+7],order=code[ip-BOOT+19];
                p[16]=H(objects+H(i<<2));p[17]=(objects+H(i<<2))>>16;
                r[4]=p[18]=H(order+i);r[3]=p[19]=(order+i)>>16;
                r[1]=order;r[2]=0;s.m_sb=((s.m_sb<<2)|(i>>14))&15;
                sr=nzsc(sr&63,0,0,r[3]);
                at=ip+24;ip+=25;cost=6;budget-=21;continue;
            }
            if(!trace && ip==draw.turn_end && budget>=14 && r[5]>code[ip-BOOT+2] && r[5]<RAM-1) {
                ++mem[code[ip-BOOT+2]];sr&=0x3ff;
                advance_cell(r,mem+r[5],sr);
                at=ip+15;ip=0x20000u|code[ip-BOOT+16];cost=5;budget-=14;continue;
            }
            if(!trace && ip==draw.turn_effect && budget>=136 &&
               prepare_effect<true>(r,mem,sr,s.m_sb,code[ip-BOOT+2])) {
                budget-=136;at=ip+159;ip+=160;cost=6;continue;
            }
            if(!trace && draw.cells && ip==draw.cells+0x20f && budget>=14 &&
               r[5]<RAM-1 && code[ip-BOOT+2]<r[5]) {
                ++mem[code[ip-BOOT+2]];
                sr&=0x3ff;
                advance_cell(r,mem+r[5],sr);
                at=ip+15;cost=5;ip=draw.cells;budget-=14;
                continue;
            }
            if(!trace && ip==draw.effect && budget>=136 &&
               prepare_effect(r,mem,sr,s.m_sb,code[ip-BOOT+2])) {
                budget-=136;at=ip+159;ip+=160;cost=6;
                continue;
            }
            sr=(sr&0x3ff)|(k<<10);cost=0;
            // DS = immediate, R4 = literal, optional load. A peripheral
            // or timer read must still stop at its own PC. Keep the high
            // bank in SR even when only the first two operations fit.
            if(!trace && budget>=2 && ip-BOOT<PINNED/2-5 &&
               code[ip-BOOT+1]==0x990c) {
                const H *q=code+(ip-BOOT);
                U addr=(k<<16)|q[2];
                r[4]=q[2];sr=nz(sr,r[4]);
                at=ip+1;ip+=3;budget-=2;cost=4;
                if(budget && ip!=hw.poll && (addr<RAM || addr-BOOT<PINNED/2)) {
                    const H *field=addr<RAM?mem+addr:code+(addr-BOOT);
                    if(q[3]==0x98e4 || q[3]==0x92e4) {
                        r[q[3]==0x98e4?4:1]=field[0];sr=nz(sr,field[0]);
                        at=ip++;--budget;cost=6;
                    } else if(budget>=2 && q[3]==0x96f4 && q[4]==0x98e4 &&
                              ip+1!=hw.poll && H(addr)!=65535 &&
                              (addr<RAM-1 || addr-BOOT<PINNED/2-1)) {
                        r[3]=field[0];r[4]=field[1];sr=nz(sr,field[1]);
                        at=ip+1;ip+=2;budget-=2;cost=6;
                    }
                }
                continue;
            }
        } else if(mode==2 && !b && a<6 && (f==9 || f==13)) {
            U sp=r[0];
            if(f==13) {
                if(sp>=RAM || sp<n || a<n) break;
                for(U i=0;i<n;i++) store(sp-i,r[a-i]);
                r[0]=sp-n;
            } else {
                if(sp>=RAM-n || a+n>=6) break;
                for(U i=1;i<=n;i++) r[a+i]=load(sp+i);
                r[0]=sp+n;
            }
            cost=4+2*n;
        } else if(a<6 && b<6 && ((op&0xf1f8)==0xe008 || (op&0xf0f8)==0xf008)) {
            U v=r[a]*r[b];
            if(f==15 && (r[b]&0x8000))v-=r[a]<<16;
            if(f==15 && (op&0x100) && (r[a]&0x8000))v-=r[b]<<16;
            r[3]=H(v);r[4]=v>>16;cost=12;
        } else if(a<6 && b<6 && (op&0xf188)==0xe108 && ((op>>4)&7)<6) {
            U bits=r[b]&31,v=r[a];
            switch((op>>4)&7) {
            case 0:r[a]=int16_t(v)>>bits;break;
            case 1:v=static_cast<int32_t>(v<<16)>>bits;r[3]|=H(v);r[4]=v>>16;break;
            case 2:r[a]=H(v<<bits);break;
            case 3:v=U(H(v))<<bits;r[3]=H(v);r[4]|=v>>16;break;
            case 4:r[a]=H(v)>>bits;break;
            case 5:v=(v<<16)>>bits;r[3]|=H(v);r[4]=v>>16;break;
            }
            cost=0;
        } else if((op&0xf1c0)==0xe040 && a<6) {
            const U bit=1u<<(op&15);
            sr=(sr&~UNSP_Z)|((r[a]&bit)?0:UNSP_Z);
            if((op&0x30)==16)r[a]|=bit;
            else if((op&0x30)==32)r[a]&=~bit;
            else if(op&0x30)r[a]^=bit;
            cost=0;
        } else if(op==0xf164) {
            U hi=H(r[4]);
            if(hi&0x8000) hi^=0xffff;
            r[2]=__builtin_clz((hi<<1)|1u)-16;
            cost=1;
        } else if(op==0xf165) {
            // Consecutive no-ops still consume their full guest budget.
            while(budget>1 && next-BOOT<PINNED/2-1 && code[next-BOOT]==0xf165) {
                executed=next++;--budget;
            }
            cost=3;
        } else break;
        at=executed;
        ip=next;
        --budget;
        if constexpr(trace) {
            if(r[0]>entry_sp || memo->overflow)break;
        }
    }
done:
    if(budget!=initial) {
        r[6]=(sr&0xffc0)|((ip>>16)&63);
        r[7]=H(ip);
        pc=at;s.m_icount=100-cost;
    }
    return budget;
}
