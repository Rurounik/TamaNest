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

// One iteration of the compiler's 32-bit restoring division helper.
// Keep both partial results and the shift buffer. Charge the precise
// branch path, so a slice ending inside an iteration uses normal decode.
static inline unsigned divide_iteration(U *r,H *bp,U &sr,U &sb) {
    U den=(U(bp[10])<<16)|bp[9];
    U rem=(r[2]<<16)|r[1];
    U q=((U(bp[3])<<16)|bp[2])<<1;
    bool subtract=rem>=den;
    unsigned slots=(rem>>16)==(den>>16)?(subtract?27:22):(subtract?25:19);
    if(subtract) {rem-=den;q|=1;}
    bp[3]=q>>16;bp[2]=H(q);
    sb=((den>>29)<<1)|(rem>>31);
    r[1]=H(rem<<1);r[2]=H(rem>>15);
    r[3]=subtract?H(q):bp[9];
    H count=H(bp[11]-1);
    r[4]=bp[11]=count;
    sr=nzsc(sr,count,0xffff,U(count)+0x10000);
    return slots;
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

// One iteration of the 64-bit restoring divide. The comparison exits
// at the first unequal high word. Retain its branch-dependent slot cost.
static unsigned divide64(U *r,H *bp,U &sr,U &sb) {
    uint64_t num=load_quad(bp+7),den=load_quad(bp+11);
    unsigned slots=15;
    for(int j=3;j>=0;j--) {
        slots+=4;
        if(!j || bp[7+j]<bp[11+j])break;
        ++slots;
        if(bp[7+j]!=bp[11+j])break;
    }
    bool sub=num>=den;
    if(sub)num-=den;
    uint64_t quotient=(uint64_t(bp[0])<<48)|(uint64_t(bp[1])<<32)|(U(bp[2])<<16)|bp[3];
    quotient=(quotient<<1)|sub;
    for(unsigned i=0;i<4;i++)bp[3-i]=H(quotient>>(16*i));
    sb=U((num>>61)<<1)|(num>>63);
    num<<=1;
    memcpy(bp+7,&num,sizeof num);
    r[1]=bp[7];r[2]=bp[8];r[3]=sub?bp[3]:bp[9];
    U count=r[4]=--bp[15];
    sr=nzsc(sr,count,0xffff,count+0x10000);
    return slots+(sub?23:15)+((count&0x8000)?5:6);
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
    if(word==0x9600 && ip==math_loop && budget>180 && memo)
        return reuse(ip,sr,budget);
    do {
        if(ip==draw.rotate && budget>=140 && !audio_sp &&
           rotate_center(r,mem,sr,s.m_sb,ip)) {
            budget-=140;at=ip+75;ip+=76;cost=6;break;
        }
        if(ip==draw.text && budget>=56) {
            U used=text_advance(r,mem,sr,s.m_sb);
            if(used) {budget-=used;at=ip+(model==DV_25?63:69);ip-=(model==DV_25?31:35);cost=5;break;}
        }
        if((ip==draw.center[0] || ip==draw.center[1] || ip==draw.center[2]) && budget>=61) {
            U used=text_center(r,mem,sr,s.m_sb,code+(ip-BOOT));
            if(used) {budget-=used;ip+=(ip==draw.center[0]?81:83);at=ip-1;cost=6;break;}
        }
        if(word==0x9409 && ip==draw.record && budget>=148 &&
           menu_record(r,mem,sr,s.m_sb,ip,code[ip-BOOT+8])) {
            budget-=148;at=ip+135;ip+=136;cost=6;break;
        }
        if(word==0x9800 && ip==draw.children && budget>=98) {
            U used=menu_children(r,mem,sr,ip,at,cost,budget);
            if(used) {budget-=used;break;}
        }
        if(word==0x9802 && ip==draw.find && budget>=61) {
            U used=menu_find(r,mem,sr,code+(ip-BOOT),ip,at,cost,budget);
            if(used) {budget-=used;break;}
        }
        if(word==0x9600 && ip==draw.scan && budget>=20) {
            U used=scan_resources(r,mem,sr,code,budget);
            if(used) {budget-=used;at=ip+24;cost=4;break;}
        }
        if(word==0x9804 && ip==draw.cells && budget>=99) {
            U used=menu_cells(r,mem,sr,code+(ip-BOOT),ip,at,cost,budget);
            if(used) {budget-=used;break;}
        }
        if(word==0x9803 && ip==draw.slots && budget>=43) {
            U used=menu_slots(r,mem,sr,s.m_sb,ip,at,cost,budget);
            if(used) {budget-=used;break;}
        }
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
            if((ip==draw.copy12[0] || ip==draw.copy12[1]) &&
               budget>=396 && copy_matrix(r,mem,sr)) {
                budget-=396;at=ip+32;ip+=33;cost=2;break;
            }
            if(ip==order_loop && budget>=130) {
                unsigned slots=order_pair(r,mem,sr,s.m_sb);
                if(slots) {budget-=slots;at=ip+147;cost=5;break;}
            }
            if((ip==hw.div64 || ip+0x17e==hw.div64) &&
               budget>=63 && r[5]<RAM-15) {
                do {
                    budget-=divide64(r,mem+r[5],sr,s.m_sb);
                } while(!(r[4]&0x8000) && budget>=63);
                if(r[4]&0x8000) {at=ip+76;ip+=79;cost=4;}
                else {at=ip+77;cost=5;}
                break;
            }
        }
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
        if(word==0x9600 && ip==draw.place && budget>=43 &&
           place_object(r,mem,sr,code[ip-BOOT+28])) {
            budget-=43;at=ip+45;ip+=46;cost=6;break;
        }
        if(word==0x961c && ip==draw.emit && budget>=216) {
            unsigned slots=emit_object(r,mem,sr,s.m_sb);
            if(slots) {budget-=slots;at=ip+231;ip+=232;cost=6;break;}
        }
        if(word==0x980a && ip==draw.copy && budget>=24) {
            unsigned slots=palette_run(r,mem,sr,budget);
            if(slots) {budget-=slots;at=ip+25;cost=4;break;}
        }
        if(word==0x980a && ip==draw.fade && budget>=68) {
            unsigned slots=fade_run(r,mem,sr,s.m_sb,budget);
            if(slots) {budget-=slots;at=ip+71;cost=5;break;}
        }
        return 0;
    } while(false);
    r[6]=(sr&0xffc0)|(ip>>16);r[7]=H(ip);
    pc=at;s.m_icount=100-cost;
    return initial-budget;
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
        at=ip;
        const H op=code[ip-BOOT];
        const U a=(op>>9)&7, f=op>>12, mode=(op>>6)&7, n=(op>>3)&7, b=op&7, k=op&63;
        U next=ip+1;
        if((op&0xb1c0)==0x9000 && a<6) {
            // The compiler emits long runs of stack copies. Decode only
            // BP accesses here. A branch, hardware hook, out-of-range
            // operand or end of the slice always leaves this path.
            H word=op;
            for(;;) {
                at=ip;
                U dest=(word>>9)&7;
                if constexpr(trace) {
                    // A long fixed-point calculation can straddle a worker
                    // slice. End at a loop head and revalidate every segment.
                    if(ip==math_loop && initial-budget>=720)goto done;
                } else if(__builtin_expect(draw.has_bp(ip),0)) {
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
                        do {
                            budget-=divide_iteration(r,mem+r[5],sr,s.m_sb);
                        } while(!trace && !(r[4]&0x8000) && budget>=27);
                        at=ip+26;
                        if(r[4]&0x8000) {ip+=27;cost=2;} else cost=4;
                        break;
                    }
                    if(ip-BOOT<PINNED/2-12 && code[ip-BOOT+1]==0xd806)goto done;
                }
                U addr=H(r[5]+(word&63));
                if(addr>=RAM)goto done;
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
                            if(q[n]==0xf02c && (q[n+1]&0xffef)==0x98e3 &&
                               budget>=6 && (field<RAM || field-BOOT<PINNED/2) &&
                               (!(q[n+1]&16) || H(sum)!=65535)) {
                                r[3]+=(q[n+1]>>4)&1;
                                r[4]=field<RAM?mem[field]:code[field-BOOT];
                                sr=nz((sr&0x3ff)|((high&63)<<10),r[4]);
                                n+=2;cost=6;
                            } else cost=2;
                            // The second immediate word shares the ADD slot.
                            ip+=n;at=ip-1;budget-=n-extra;break;
                        }
                        r[3]=lo;r[4]=hi;sr=nz(sr,hi);
                        ip+=2;at=ip-1;budget-=2;cost=6;break;
                    }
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
            if(!trace && op==0x0043 && ip==draw.group && budget>=159) {
                unsigned slots=setup_group(r,mem,sr,s.m_sb,code+(ip-BOOT));
                if(slots) {
                    budget-=slots;at=ip+168;ip+=169;cost=6;
                    continue;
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
                ++at;++next;--budget;
            } else sr=nzsc(sr,low,k,sum);
        } else if((op&0xfff8)==0xf028 && b<6) {
            // Copy only complete iterations of the verified banked
            // transfer loop. The normal bus handles wraps and MMIO.
            if(!trace && ip==draw.transfer && budget>=7 && r[1] && r[1]<RAM &&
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
            // DS setup followed by a load, optionally postincrementing.
            // Leave I/O, page faults and segment wrap to the normal bus.
            U read=code[ip-BOOT+1],dst=(read>>9)&7,src=read&7;
            if((read&0xf1e8)==0x90e0 && src<6 && dst<6 && budget>=2 &&
               ip-BOOT<PINNED/2-2 && (read!=0x98e4 || ip+1!=hw.poll)) {
                U addr=((sr&0xfc00)<<6)|r[src];
                if((addr<RAM || addr-BOOT<PINNED/2) && (!(read&16) || H(addr)!=0xffff)) {
                    U v=addr<RAM?load(addr):code[addr-BOOT];
                    if(read&16)r[src]=H(addr+1);
                    r[dst]=v;sr=nz(sr,v);cost=6;
                    ++at;++next;--budget;
                }
            }
        } else if(op==0xda88 && budget>=3 && ip-BOOT<PINNED/2-4 &&
                  r[0]<RAM && r[0]>=1) {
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
            if(!trace && ip==draw.norm && budget>=18 && r[0]<RAM-4 && r[0]+2!=audio_sp) {
                H *bp=mem+r[0];
                budget-=normalise(r,bp);
                sr=bp[1];at=ip+19;ip=((sr&63)<<16)|bp[2];r[0]+=2;
                cost=8;continue;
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
            const H *p=code+(ip-BOOT);
            U sub=(p[1]&0xffc0)==0x2040;
            if(p[1+sub]==0x0b08 && p[2+sub]==1) {
                U sp=H(r[0]-1-(sub?(p[1]&63):0));
                store(r[0],H(r[5]));r[0]=sp;r[5]=H(sp+1);
                sr=nzsc(sr,sp,1,sp+1);
                at=ip+1+sub;next=at+2;cost=4;budget-=1+sub;
            } else {store(r[0]--,H(r[5]));cost=6;}
        } else if(f<=13 && mode!=2 && a<6 && f!=5 && f!=7) {
            U x=H(r[a]),y,addr=0;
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
            next++;
            store(sp,H(next));store(sp-1,(sr&0xffc0)|(next>>16));
            r[0]=sp-2;next=(k<<16)|code[ip-BOOT+1];cost=9;
            if constexpr(!trace) {
                if(memo && budget>180 && candidates[next&255]==(next>>8) && next>=BOOT) {
                    U used=reuse(next,sr,budget-1);
                    if(used) {
                        budget-=used;
                        sr=r[6];next=cpu.pc();at=pc;cost=100-s.m_icount;
                    }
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
            if(sp+2==audio_sp) {ip=next;--budget;break;}
        } else if((op&0xffc0)==0xfe80) {
            next=(k<<16)|code[ip-BOOT+1];cost=5;
        } else if((op&0xffc0)==0xfe00) {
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
            cost=3;
        } else break;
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
