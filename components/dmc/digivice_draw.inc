// SPDX-License-Identifier: GPL-3.0-or-later
// Native spans for the unSP display-list builder. Addresses are word PCs.
// Check the entire span at open, then validate each call's data and slice.
// All outputs, including scratch words, are guest state. No texture or
// palette values are assumed constant between calls.
struct DrawOps {
    U row_copy[2]={},frame_word=0;
    U stream_copy=0,tile_size=0,menu_args[2]={};
    U upload=0,settle=0,sum_words=0,glyph[2]={},advance=0;
    U ratio=0,norm64=0,shl64=0,high=0,low=0;
    U parent=0,append=0,factors=0,coord=0,indices[2]={};
    U fifo=0,bright[4]={},effect_cell=0;
    U transform_args[3]={},init_args=0,init_flags=0,dimensions=0;
    U begin[4]={},countdown=0,child=0,origin=0,angle=0,angle_result=0,skip_fade=0,shade=0;
    U ark_fill=0,ark_search=0;
    U window=0,axes=0,bank[3]={},palette_row=0,div16=0;
    U vector=0,opacity=0,descriptor=0;
    U magnitude=0,history=0,length=0,attributes=0;
    U channels[3]={},actor=0,root_step=0,second_step=0;
    bool imu=false,selector=false;
    U sensor=0;
    U ark_alloc=0,ark_desc=0,ark_zero=0,ark_map=0;
    U ark_xy=0,ark_pose=0,ark_obj=0,ark_scale=0,walk[3]={};
    U turn_emit=0,turn_tile=0,turn_init=0,turn_end=0;
    U turn_begin=0,turn_xy=0,turn_effect=0,lookup=0;
    U emit=0,copy=0,scale=0,mul=0,small=0,wide=0,place=0,norm=0;
    U copy12[2]={},point=0,offset=0,resize=0;
    U cell=0,group=0,effect=0,stage[2]={},spin=0;
    U cells=0,slots=0,find=0,scan=0,record=0,children=0;
    U text=0,center[3]={},transfer=0,fade=0,particles=0,rotate=0;
    // Double the number of buckets within the same 256 bytes. The high
    // product byte separates all 74 Red sites. A partial tag or a collision
    // can only cause an extra lookup. native_bp checks the full PC again.
    static U bucket(U pc) {return (pc*26032277u)>>24;}
    // Most PUSH BP instructions start ordinary guest functions. A
    // 256-bit filter bypasses the special-function checks on a miss.
    // A collision still requires the full, validated PC below.
    U entries[8]={};
    void select_entries(U mul64,U shift64) {
        for(U ip:{begin[0],begin[1],begin[2],begin[3],ratio,cell,point,resize,offset,
                  norm,mul,small,wide,mul64,shift64,shl64,norm64,sensor,sensor+104}) {
            if(ip)entries[bucket(ip)>>5]|=1u<<(bucket(ip)&31);
        }
    }
    bool special_entry(U ip) const {
        U b=bucket(ip);
        return entries[b>>5]&(1u<<(b&31));
    }
    B bp_site[256]={};
    void add_bp(U pc) {
        if(pc-BOOT>=PINNED/2)return;
        B &tag=bp_site[bucket(pc)];
        const B value=B(pc>>6);
        tag=!value || (tag && tag!=value)?0xff:value;
    }
    bool has_bp(U pc) const {
        B tag=bp_site[bucket(pc)];
        return tag && (tag==B(pc>>6) || tag==0xff);
    }
    // The tag and low byte of the bucket identify the complete word PC.
    // Bits 12..30 select a shared block by its D-Ark layout address.
    // The top bit distinguishes the shorter (384 slot) descriptor budget.
    U hot[256]={},multiplier=0;
    U hot_index(U pc) const {return (pc^((pc>>9)*multiplier))&255;}
    U hot_key(U pc) const {
        const U word=hot[hot_index(pc)];
        return (word&4095)==(pc>>8)?word>>12:0;
    }
    bool fast_site(U pc) const {return hot_key(pc)!=0;}
    template<class Match>
    __attribute__((optimize("Os"),noinline)) void setup(DvModel model,Match match) {
        const U copy_loop=model==DV_D3?0x56420:model==DV_25?0x51982:0x5f91a;
        if(match(copy_loop,19,0x8299aa71))stream_copy=copy_loop;
        // All three use the same compiler. Only register exact, complete
        // matches, including relocated branches and stack layout changes.
        // A blank entry means the cartridge needs its own implementation.
        struct Span { U pc,hash; };
        struct Group { Span ark,d3,white; H length; B first,count; };
        static constexpr Group groups[]={
            {{0x123fc,0x67e66588},{0x16f3a,0x67e66588},{0,0}             , 18, 0,1},
            {{0x124af,0x98ed7f8d},{0,0}             ,{0,0}             ,147, 1,1},
            {{0x25a2f,0x1417b9c5},{0x2a145,0x12bcd5a8},{0x28d37,0xe7d79432}, 96, 2,4},
            {{0x25b3c,0x93de49fd},{0x2a252,0xe95b170f},{0x28e44,0x71306089},301, 6,1},
            {{0x285b1,0x7f6569df},{0x2cd0c,0x7f6569df},{0x2e055,0x7f6569df},135, 7,1},
            {{0x114f0,0xc95814b6},{0x171b3,0xc95814b6},{0,0}             , 69, 8,1},
            {{0x11574,0x10999d3e},{0x17237,0x10999d3e},{0,0}             ,216, 9,1},
            {{0x12236,0x0061f57a},{0x17ebd,0xf21f31e2},{0,0}             ,254,10,3},
            {{0x12413,0xce4b4172},{0,0}             ,{0,0}             ,156,13,3},
            {{0x490f3,0x49d296fd},{0x44cfe,0x49d296fd},{0x431e4,0xc35fbc75}, 56,16,2},
            {{0x4914b,0x48708960},{0x44d56,0x48708960},{0,0}             , 25,18,1},
            {{0x39653,0x98d17af2},{0x3c10d,0xeedffdef},{0,0}             , 94,19,4},
            {{0x125bb,0xf81cf1de},{0x181c4,0x75789f49},{0x14c8f,0xa0aa0063},120,23,3},
            {{0x5fe21,0xa1adf69e},{0x56756,0xbec1ecea},{0x51cb8,0xeb7498a4},182,26,4},
            {{0x5fb5a,0xa7663252},{0x56660,0xe9da6b99},{0x51bc2,0x6aa006ca}, 25,30,2},
            {{0x60a2f,0x0a6716e9},{0x574cd,0x7b26b1e6},{0x529b6,0xc729c9a2}, 94,32,2},
            {{0x1d7de,0x2cebaa0f},{0x1f317,0x18a9944c},{0x1f88c,0x545627ef},277,34,4},
            {{0x289ea,0x65cb8adf},{0x2d145,0x65cb8adf},{0x2e48e,0x65cb8adf}, 96,38,1},
            {{0x280f0,0xfee368c1},{0x2c84b,0xfff3a110},{0x2db94,0x8de10f46}, 18,39,1},
            {{0x28291,0x09bd7017},{0x2c9ec,0x30c3908c},{0x2dd35,0xc2478110}, 61,40,1},
            {{0x4b8f8,0x8d401f0e},{0x46ce1,0x8d401f0e},{0x436d5,0x4d4361ee}, 36,41,1},
            {{0x3158f,0xb35af9c5},{0x38ecd,0x2c6f4d7e},{0x366a4,0xff31e192}, 71,42,2},
            {{0x31d04,0x53a8b488},{0x39642,0xca8db460},{0x36e19,0xb2441d28},139,44,2},
            {{0x0fedf,0x58cfcc88},{0x387a3,0x2333d205},{0x35039,0x669b7d9c},140,46,2},
            {{0x1d629,0x7f9f6d4b},{0x1f162,0x7f9f6d4b},{0x1f6d7,0x7f9f6d4b}, 42,48,1},
            {{0x11395,0xe0ca374f},{0x17058,0xe0ca374f},{0,0}             , 77,49,1},
            {{0x113e2,0xd1533f2e},{0x170a5,0x4967be9e},{0,0}             ,121,50,5},
            {{0x1203a,0xfc5c8a4a},{0x17cc1,0x60beeb12},{0,0}             , 99,55,5},
            {{0x1145b,0x816fe3f0},{0x1711e,0x612bc2de},{0,0}             , 57,60,1},
        };
        static constexpr B offsets[]={
            0,0,0,14,34,68,0,0,0,0,0,87,184,0,15,30,
            0,28,0,0,12,69,76,0,17,59,0,33,41,171,0,14,
            0,87,10,52,80,129,0,0,0,0,0,32,0,107,0,106,
            0,0,18,38,58,79,100,16,32,48,65,82,0,
        };
        static_assert(sizeof(offsets)==61);
        multiplier=model==DV_ARK?58u:model==DV_D3?24u:23u;
        selector=true;
        for(auto &g:groups) {
            const Span &site=model==DV_ARK?g.ark:model==DV_D3?g.d3:g.white;
            if(!site.pc)continue;
            const bool desc=g.first>=34;
            if(!match(site.pc,g.length,site.hash) ||
               (g.ark.pc==0x25b3c && !match(site.pc+0x6c1,3,0x80610e8d))) {
                if(desc)selector=false;
                continue;
            }
            for(U j=0;j<g.count;j++) {
                U offset=offsets[g.first+j],pc=site.pc+offset;
                U key=g.ark.pc+offset;
                hot[hot_index(pc)]=(pc>>8)|(key<<12)|(desc?0x80000000u:0u);
            }
        }
        if(model==DV_ARK) {
            if(match(0x4be00,86,0xce025444))ark_fill=0x4be00;
            if(match(0x4bba1,95,0xd3eeba28))ark_search=0x4bba4;
            if(match(0x1ffed,18,0x4c7b4394)) {
                if(match(0x16904,64,0x01df4b66))actor=0x16904;
                if(match(0x107c5,64,0x1bcb14f6))walk[0]=0x107c5;
                if(match(0x10829,62,0x61fb8207))walk[1]=0x10829;
                if(match(0x1088c,64,0xb3d807de))walk[2]=0x1088c;
            }
            if(match(0x39605,78,0xf8191462) && match(0x396b1,5,0xaa221e1e))ark_alloc=0x39605;
            if(match(0xe904,20,0xbfaf2e22))ark_zero=0xe904;
        }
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
        // Shared compiler output at different word addresses. Verify
        // each whole span separately, including any library it calls.
        // A zero entry denotes an unsupported layout.
        struct Shared {
            U map,desc,bank0,bank1,bank2,paint,probe,upper,lower;
            U shift,normalise,append,factors,indices,flags,dimensions;
        };
        static constexpr Shared shared[]={
            {},
            {0x2af3b,0x3c131,0x3c045,0x3c0a9,0x3c18e,0x3c1d4,0x20280,0x20adb,0x20b34,
             0x57989,0x57ad9,0x17f75,0x17f2f,0x3627a,0x2c876,0x2cd28},
            {0x26815,0x39677,0x3958b,0x395ef,0x396d4,0x3971a,0x1dd49,0x1e5a4,0x1e5fd,
             0x60eeb,0x6103b,0x122ee,0x122a8,0x2f2b2,0x2811b,0x285cd},
            {0x29b0c,0,0,0,0x3965b,0x396a1,0x23426,0x23c81,0x23cda,
             0x52dee,0x52f6d,0x14a5a,0x14a14,0x33ab8,0x2dbbf,0x2e071}
        };
        const auto &v=shared[model];
        if(mul && match(p.emit-22,22,0x680bfe81))ark_obj=p.emit-22;
        if(v.desc && match(v.desc,33,0xc2140246))ark_desc=v.desc;
        if(match(v.map,35,0xd5eda25f))ark_map=v.map;
        if(match(v.map+0x11d,41,0x794b2409))ark_xy=v.map+0x11f;
        if(match(v.map+0x1c8,41,0x0abacd59))ark_pose=v.map+0x1ca;
        if(mul && v.bank0 && match(v.bank0,22,0x9ccc8eb9))bank[0]=v.bank0;
        if(mul && v.bank1 && match(v.bank1,22,0xf3e7cd9d))bank[1]=v.bank1;
        if(mul && match(v.bank2,26,0x7886bdf5))bank[2]=v.bank2;
        if(match(v.paint,51,0x34aaefc6))palette_row=v.paint;
        if(mul && match(v.probe,40,0xe98cd590))magnitude=v.probe;
        if(match(v.upper,61,0x217f6b35))high=v.upper;
        if(match(v.lower,61,0x3c46587c))low=v.lower;
        if(match(v.shift,57,0x0c86b86a))shl64=v.shift;
        if(match(v.normalise,38,0x08cab038))norm64=v.normalise;
        if(v.append && match(v.append,70,model==DV_25?0xc902b089:0x8b4af9e9))append=v.append;
        if(mul && v.factors && match(v.factors,40,model==DV_25?0xe1ef1a0d:0xebc8db45))factors=v.factors;
        if(match(v.indices,42,0x4340d783))indices[1]=v.indices;
        if(match(v.flags,75,0x3b69ac56))init_flags=v.flags;
        if(match(v.dimensions,59,0xaf608afb))dimensions=v.dimensions;
        if(model==DV_ARK && norm==0x9feb && match(0x60140,159,0x9c074030) &&
           match(0x61142,10,0xb952c43d) && match(0x60fec,40,0x60acb35f))ratio=0x60140;
        if(model==DV_ARK) {
            if(match(0x1daec,162,0x40f10da2))window=0x1daec;
            if(ratio && mul && match(0x1dcb2,150,0x8f795253))axes=0x1dcb2;
            if(match(0x5ff95,107,0x79705b3c) && match(0x6112d,11,0x3bbad3bf) &&
               match(0x6114c,10,0x5e94ca4f) && match(0x6116f,8,0xc63fda96))div16=0x5ff95;
            if(ratio && match(0x1e4df,197,0x3df5fb86))history=0x1e4df;
            if(match(0x12542,119,0x78d2e87c))length=0x12542;
            if(match(0x12636,168,0x1ce9e2b1))attributes=0x12636;
            if(norm64 && match(0x5fa92,246,0x2d3aefa2))ark_scale=0x5fa96;
            imu=match(0x5dc53,54,0x81de6c98) && match(0x5dc89,46,0xa8a72815)
                && match(0x5dcb7,104,0x27742e25) && match(0x5dd1f,122,0x0bf68b94);
        }
        if(model==DV_ARK) {
            // The rotated sprite path uses a different stack layout.
            // Validate each segment independently, including the code
            // around the multiply and both sides of its list loop.
            if(match(0x28824,232,0x94170154))turn_emit=0x28824;
            if(mul && match(0x2880e,22,0x60bca9b1))turn_tile=0x2880e;
            if(match(0x2876b,160,0x3d2fae5f))turn_effect=0x2876b;
            if(match(0x286ba,25,0x84b18cb4))turn_init=0x286ba;
            if(match(0x286d3,38,0x5e214c29))turn_begin=0x286d3;
            if(match(0x28745,27,0x0e2dbb38))turn_xy=0x28745;
            if(match(0x2890c,17,0x1db6c735))turn_end=0x2890c;
            if(mul && match(0x102b5,123,0xa10276b5))lookup=0x102b5;
            if(match(0x12194,51,0x2b6e2743))transform_args[0]=0x12194;
            if(match(0x121c8,29,0x9b93d566))transform_args[1]=0x121c8;
            if(match(0x121e5,30,0x5101c327))transform_args[2]=0x121e5;
            if(match(0x11fb7,118,0xc0adbd93))parent=0x11fb7;
            if(match(0x123e2,26,0xc5bac531))coord=0x123e2;
            if(match(0x2f208,35,0x364a7a5b))indices[0]=0x2f208;
            if(match(0x941b,121,0xd11fe614))fifo=0x941b;
            if(match(0x397f9,81,0xdf92c861))bright[0]=0x397f9;
            if(match(0x39ac0,75,0xa88833af))bright[1]=0x39ac0;
            if(match(0x2f4db,130,0x98c9111a))effect_cell=0x2f4db;
            if(match(0x28102,24,0x93865269))init_args=0x28102;
            if(match(0x3951e,49,0x394426d7))begin[0]=0x3951e;
            if(bank[0] && match(0x39582,9,0xcdf5017d))begin[1]=0x39582;
            if(bank[1] && match(0x395d2,29,0xc1f94e00))begin[2]=0x395d2;
            if(match(0x10c00,127,0xc4985b54))child=0x10c00;
            if(match(0x12206,48,0x24ef9f63))origin=0x12206;
            if(shl64 && match(0x4bcdc,113,0x4bfbfade))angle=0x4bcdc;
            if(match(0x4bd4e,44,0x7a303c9e))angle_result=0x4bd4e;
            if(match(0x39a23,20,0xd00c80a6))skip_fade=0x39a23;
            if(match(0x39a75,75,0xe7ea74fe))shade=0x39a75;
        }
        // Other families use the same algorithms with relocated calls.
        // Check the exact code at every site and each external helper.
        // The data tables, scratch registers and execution cost remain live.
        if(imu)sensor=0x5dcb7;
        if(model==DV_D3 || model==DV_25) {
            bool d3=model==DV_D3;
            U div=d3?0x56ac1:0x09f61;
            if(norm==shifts[model] && match(div,159,d3?0x5745fc2c:0x92ed7655) &&
               match(d3?0x57bd7:0x530a4,10,0xb952c43d) &&
               match(d3?0x57a8a:0x52f1e,40,0x60acb35f))ratio=div;
            U short_div=d3?0x57275:0x526f8;
            if(match(short_div,107,d3?0x5f461f70:0xf472e128) &&
               match(d3?0x57bcc:0x5308f,11,0x3bbad3bf) &&
               match(d3?0x2fff6:0x5309a,10,0x5e94ca4f) &&
               match(d3?0x57bfb:0x4fff8,8,0xc63fda96))div16=short_div;
            U wide_div=d3?0x56598:0x51afa;
            if(norm64 && match(wide_div,246,d3?0x5e1cb385:0x983c73e1))ark_scale=wide_div+4;
            U fill=d3?0x471e9:0x43bb3;
            if(match(fill,86,d3?0x42e83979:0x7c3e5a39))ark_fill=fill;
            U search=d3?0x46f8a:0x43954;
            if(match(search,95,d3?0x03b7007b:0x6e816afb))ark_search=search+3;
            U poll=d3?0x548cd:0x4fa29;
            imu=match(poll,54,d3?0x8c7040ba:0xa0e37655) &&
                match(poll+54,46,d3?0xc18bf791:0x830ddfb1) &&
                match(poll+100,104,d3?0x2eb7a76d:0x0c08f5c5) &&
                match(poll+204,122,d3?0x1933e183:0x716d5a14);
            if(imu)sensor=poll+100;
            U filter=d3?0x20023:0x23264;
            if(match(filter,162,d3?0xf254e42b:0x4871da4e))window=filter;
            U xyz=d3?0x201e9:0x2338f;
            if(ratio && mul && match(xyz,150,d3?0x900e1044:0x4d79fe8a))axes=xyz;
            U hist=d3?0x20a16:0x23bbc;
            if(ratio && match(hist,197,d3?0xc7a2d5f9:0xacb5dbc3))history=hist;
            U angle_pc=d3?0x470c5:0x43a8f;
            if(shl64 && match(angle_pc,113,d3?0x36f97715:0x73b7be51))angle=angle_pc;
            if(match(angle_pc+114,44,d3?0x4e41407b:0x77b12963))angle_result=angle_pc+114;
            U head=d3?0x16488:0x131c1;
            if(mul) {
                if(match(head,64,d3?0x673e2692:0x8467353e))walk[0]=head;
                if(match(head+100,62,d3?0x56f1bcf3:0x0c5bf659))walk[1]=head+100;
                if(match(head+199,64,d3?0x233184d6:0xf611033a))walk[2]=head+199;
            }
            U child_pc=d3?0x168c3:0x135fc;
            if(match(child_pc,127,d3?0x925c6b08:0x8892d922))child=child_pc;
            auto verified=[&](U addr,U words,U first,U second) {
                return match(addr,words,d3?first:second)?addr:0u;
            };
            length=verified(d3?0x1814b:0x14c16,119,0xf0b24b46,0x7a85b0c2);
            attributes=verified(d3?0x1823f:0x14d0a,168,0xdd52d12d,0xdd52d12d);
            vector=verified(d3?0x19189:0x19a42,132,0x1a30b33e,0x60457061);
            opacity=verified(d3?0x19236:0x19aef,97,0xfc1519e0,0xfc1519e0);
            descriptor=verified(d3?0x1929a:0x19b53,256,0x97a59b6b,0x97a59b6b);
            // Recheck the copy in guest RAM before every use. The same
            // addresses also host unrelated code during reset.
            if(match(0x1fd68,28,0xfe143bfc))upload=0x1fd68;
            if(match(0x952d,11,0x36a561a9))settle=0x952d;
            if(!d3 && match(0x3700f,16,0xc1ac08e4))sum_words=0x3700f;
            if(!d3 && match(0x33a18,11,0x521b0079))indices[0]=0x33a18;
            for(U j=0;j<2;j++) {
                U addr=(d3?0x36509:0x33d47)+j*0x256;
                if(match(addr,25,0x703b9677))glyph[j]=addr;
            }
            U next=d3?0x3669f:0x33edd;
            if(match(next,11,0x3ba7ba12))advance=next;
            if(match(0x941b,134,d3?0x0e9120e0:0xb02a2960))fifo=0x941b;
            // These loops share the instruction layout, but the data bank,
            // sprite limit and continuation PC depend on the cartridge.
            turn_emit=verified(d3?0x2cf7f:0x2e2c8,232,0x94170154,0x94170154);
            if(mul)turn_tile=verified(d3?0x2cf69:0x2e2b2,22,0x60bca9b1,0x60bca9b1);
            turn_effect=verified(d3?0x2cec6:0x2e20f,160,0xb2b30ee6,0x95844854);
            tile_size=verified(d3?0x2cddc:0x2e125,57,0x17bb5775,0xabf227da);
            U menu_pc=d3?0x18bc7:0x19480;
            if(match(menu_pc,31,0x48a2f813))menu_args[0]=menu_pc;
            if(match(menu_pc+50,31,0xabb4dd8c))menu_args[1]=menu_pc+50;
            turn_init=verified(d3?0x2ce15:0x2e15e,25,0x77d66eb4,0xa8172df0);
            turn_begin=verified(d3?0x2ce2e:0x2e177,38,0xa9b5df96,0x7bdf9093);
            turn_xy=verified(d3?0x2cea0:0x2e1e9,27,0xeb30d0fe,0x5f2fa640);
            turn_end=verified(d3?0x2d067:0x2e3b0,17,0x0038009c,0x497b7090);
            bright[0]=verified(d3?0x3c2b3:0x39780,81,0x7f4d91f0,0xf89bc247);
            bright[1]=verified(d3?0x3c57a:0x39a47,75,0x9f2123a9,0x05a56204);
            bright[2]=verified(d3?0x3c25a:0x39727,81,0x1dbaac56,0xe4102d56);
            bright[3]=verified(d3?0x3c3e7:0x398b4,75,0x553acc20,0xab4ce6c7);
            skip_fade=verified(d3?0x3c4dd:0x399aa,20,0x81a09f4e,0xc0f8d854);
            shade=verified(d3?0x3c52f:0x399fc,75,0xb73f823b,0x01b5ec7f);
            effect_cell=verified(d3?0x364a3:0x33ce1,130,0x5b21b94c,0x9a99f424);
            init_args=verified(d3?0x2c85d:0x2dba6,24,0xc368f560,0x52b957cb);
            if(ratio) {
                root_step=verified(d3?0x46e5d:0x43827,27,0xd22118e3,0x4c3e4245);
                second_step=verified(d3?0x46e9f:0x43869,27,0xd22118e3,0x4c3e4245);
            }
            if(d3) {
                if(match(0x170a5,121,0x4967be9e))channels[0]=0x170a5;
                if(match(0x17cc1,99,0x60beeb12))channels[1]=0x17cc1;
                if(mul && match(0x1a0b1,64,0x4902dbed))actor=0x1a0b1;
                if(match(0x12c21,20,0xc3401c98))ark_zero=0x12c21;
                if(match(0x3c0bf,78,0x9a1adbee) && match(0x3c16b,5,0xd7276c5e))ark_alloc=0x3c0bf;
                if(match(0x3bfd8,49,0xfb49ef46))begin[0]=0x3bfd8;
                if(bank[0] && match(0x3c03c,9,0xa8799406))begin[1]=0x3c03c;
                if(bank[1] && match(0x3c08c,29,0xf4e44959))begin[2]=0x3c08c;
                if(match(0x17c3e,118,0xebaae842))parent=0x17c3e;
                if(match(0x17e8d,48,0x4043f8f2))origin=0x17e8d;
                if(match(0x361d0,35,0x0ba78197))indices[0]=0x361d0;
                if(match(0x17e1b,51,0x9a23a14e))transform_args[0]=0x17e1b;
                if(match(0x17e4f,29,0x92dd68ed))transform_args[1]=0x17e4f;
                if(match(0x17e6c,30,0x1127a21b))transform_args[2]=0x17e6c;
            } else {
                // The 25th allocator uses a shorter stack frame and a
                // different live bit table from the other two programs.
                if(match(0x39594,78,0x8b72b074) && match(0x39638,5,0x6bbfb8be))ark_alloc=0x39594;
                if(mul && match(0x39522,22,0x01a96874))bank[0]=0x39522;
                if(mul && match(0x3957e,22,0x4c3655f9))bank[1]=0x3957e;
                if(bank[0] && match(0x39519,9,0x15132624))begin[1]=0x39519;
                if(bank[1] && match(0x39561,29,0xe800e756))begin[2]=0x39561;
                if(match(0x1473f,90,0x775ef23e))parent=0x1473f;
                if(match(0x13d3c,53,0xb8bbf0f1))frame_word=0x13d3c;
                if(match(0x13bf3,43,0x846186d8))begin[3]=0x13bf3;
                if(match(0x13c97,57,0xca1dd428))countdown=0x13c97;
                if(match(0x14900,51,0x313a43c5))transform_args[0]=0x14900;
                if(match(0x14934,29,0x1416044e))transform_args[1]=0x14934;
                if(match(0x14951,30,0x6a5a5203))transform_args[2]=0x14951;
                if(match(0x14972,48,0x55bc3769))origin=0x14972;
                if(match(0x13c1e,121,0xb0ae06e2))channels[0]=0x13c1e;
                if(match(0x147a6,99,0x747e8c66))channels[1]=0x147a6;
            }
        }
        // Two display list copies share a loop. Different local
        // offsets get distinct checksums before enabling the handler.
        static constexpr U row_sites[][2]={
            {},{0x18f3b,0x18f70},
            {0x15776,0x157ab},
            {0x197f4,0x19829}};
        static constexpr U checks[]={0xb7292c62,0x8b7f751a};
        for(U i=0;i<2;i++) {
            U at=row_sites[model][i];
            if(match(at,33,checks[i]))row_copy[i]=at;
        }
        if(match(p.copy,26,0x59d8d5c9))copy=p.copy;
        if(match(p.scale,57,p.scale_id))scale=p.scale;
        if(match(p.small,508,p.small_id))small=p.small+0x170;
        if(match(p.wide,500,p.wide_id))wide=p.wide+0x169;
        if(model==DV_25 && match(0x19009,120,0x84772b0c))channels[2]=0x19009;
        if(model==DV_D3 && match(0x18750,120,0x1d508ee8))channels[2]=0x18750;
        if(!wide || !small)channels[0]=channels[1]=channels[2]=0;
        if(model==DV_ARK && ratio==0x60140 && match(0x4bab6,27,0xf4129944))root_step=0x4bab6;
        if(model==DV_ARK && wide==0x31d04 && small==0xfedf) {
            if(match(0x113e2,121,0xd1533f2e))channels[0]=0x113e2;
            if(match(0x1203a,99,0xfc5c8a4a))channels[1]=0x1203a;
        }
    }
    // Resolve the native handler once at cartridge open. The separate
    // tag filter is deliberately unchanged, as it also bounds CPU turns.
    enum class Path : B {
        None,RowCopy,TileSize,
        RootStep,Actor,Walk,TransformArgs,InitArgs,InitFlags,
        Dimensions,Child,Parent,Append,Factors,Coord,
        Indices,Origin,Angle,AngleResult,SkipFade,Bright,
        EffectCell,Shade,ArkFill,ArkSearch,Window,Axes,
        Bank,PaletteRow,Div16,Magnitude,History,Length,
        Attributes,Channels,ArkScale,ArkAlloc,ArkDesc,ArkObj,
        ArkZero,Rotate,Text,Center,Record,Children,
        Find,High,Scan,Cells,Slots,Stack,
        Stage,Place,Emit,TurnEmit,TurnTile,TurnBegin,
        TurnXy,Lookup,Copy,Fade,SumWords,Glyph,Advance,Opacity,Descriptor,
    };
    // Compact key includes the entire pinned PC. Linear probing also
    // covers D-3 and 25th sites that share a D-Ark bucket.
    U handlers[256]={};
    Path route(U ip) const {
        U i=bucket(ip);
        while(handlers[i]) {
            if((handlers[i]&0xffffff)==ip)return Path(handlers[i]>>24);
            i=(i+1)&255;
        }
        return Path::None;
    }
    __attribute__((noinline)) void add(Path path,U pc) {
        if(pc-BOOT>=PINNED/2)return;
        add_bp(pc);
        U i=bucket(pc);
        while(handlers[i] && (handlers[i]&0xffffff)!=pc)i=(i+1)&255;
        handlers[i]=pc|(U(path)<<24);
    }
    __attribute__((optimize("Os"),noinline)) void select_bp(U order,U div64) {
        for(U ip:row_copy)add(Path::RowCopy,ip);
        add(Path::TileSize,tile_size);
        add(Path::SumWords,sum_words);
        add(Path::Glyph,glyph[0]);add(Path::Glyph,glyph[1]);
        add(Path::Advance,advance);
        add(Path::RootStep,root_step);
        add(Path::Actor,actor);
        for(U ip:{walk[0],walk[1],walk[2]})add(Path::Walk,ip);
        for(U ip:{transform_args[0],transform_args[1],transform_args[2]})add(Path::TransformArgs,ip);
        add(Path::InitArgs,init_args);
        add(Path::InitFlags,init_flags);
        add(Path::Dimensions,dimensions);
        add(Path::Child,child);
        add(Path::Parent,parent);
        add(Path::Append,append);
        add(Path::Factors,factors);
        add(Path::Coord,coord);
        for(U ip:{indices[0],indices[1]})add(Path::Indices,ip);
        add(Path::Origin,origin);
        add(Path::Angle,angle);
        add(Path::AngleResult,angle_result);
        add(Path::SkipFade,skip_fade);
        for(U ip:bright)add(Path::Bright,ip);
        add(Path::EffectCell,effect_cell);
        add(Path::Shade,shade);
        add(Path::ArkFill,ark_fill);
        add(Path::ArkSearch,ark_search);
        add(Path::Window,window);
        add(Path::Axes,axes);
        for(U ip:{bank[0],bank[1],bank[2]})add(Path::Bank,ip);
        add(Path::PaletteRow,palette_row);
        add(Path::Div16,div16);
        add(Path::Magnitude,magnitude);
        add(Path::History,history);
        add(Path::Length,length);
        add(Path::Length,vector);
        add(Path::Opacity,opacity);
        add(Path::Descriptor,descriptor);
        add(Path::Attributes,attributes);
        for(U ip:channels)add(Path::Channels,ip);
        add(Path::ArkScale,ark_scale);
        add(Path::ArkAlloc,ark_alloc);
        for(U ip:{ark_desc,ark_map,ark_xy,ark_pose,copy12[0],copy12[1]})add(Path::ArkDesc,ip);
        add(Path::ArkObj,ark_obj);
        add(Path::ArkZero,ark_zero);
        add(Path::Rotate,rotate);
        add(Path::Text,text);
        for(U ip:{center[0],center[1],center[2]})add(Path::Center,ip);
        add(Path::Record,record);
        add(Path::Children,children);
        add(Path::Find,find);
        for(U ip:{high,low})add(Path::High,ip);
        add(Path::Scan,scan);
        add(Path::Cells,cells);
        add(Path::Slots,slots);
        for(U ip:{particles,spin,order,div64,div64-0x17e})add(Path::Stack,ip);
        for(U ip:{stage[0],stage[1]})add(Path::Stage,ip);
        add(Path::Place,place);
        add(Path::Emit,emit);
        add(Path::TurnEmit,turn_emit);
        add(Path::TurnTile,turn_tile);
        add(Path::TurnBegin,turn_begin);
        add(Path::TurnXy,turn_xy);
        add(Path::Lookup,lookup);
        add(Path::Copy,copy);
        add(Path::Fade,fade);
    }
} draw;

// The ROM fills local RAM through emulated channel zero. Its completion
// bit is synchronous for this exact operation. Never fold a peripheral
// destination, overlapping call frame, interrupt or a short slice.
__attribute__((noinline))
bool ark_ram_fill(U *r,U &sr,U &ip,U &at,int &cost) {
    const U bp=r[5];
    if(bp<2 || bp>=RAM-9 || r[0]!=bp-1 || audio_sp || irq ||
       dac[0].request || dac[1].request)return false;
    H *p=ram+bp;
    const U dst=p[5],n=p[8];
    if(p[6] || p[9] || !dst || !n || dst>=RAM || n>RAM-dst ||
       (dst<=bp+9 && dst+n>bp-1))return false;
    p[1]=H(n);p[0]=p[7];
    r[1]=p[-1]=cpu.get_fr();
    write16(0x7a80,0x200);
    reg(0x7a81)=H(bp);reg(0x7a84)=0;
    reg(0x7a82)=H(dst);reg(0x7a85)=0;
    reg(0x7a83)=H(n);reg(0x7a86)=0;
    write16(0x7a80,0x89);
    write16(0x7abf,1);
    cpu.set_fr(H(r[1]));
    r[2]=1;r[3]=0x7abf;r[4]=0;
    r[0]=bp+4;r[5]=p[2];sr=p[3];
    at=ip+85;ip=((sr&63)<<16)|p[4];cost=10;
    return true;
}

// One or more whole iterations of the Red resource search. Read the
// current table, including the end marker, directly from pinned ROM.
// Stop before an iteration that would leave the initial unsigned range.
__attribute__((noinline))
U ark_lookup(U *r,H *mem,U &sr,U &sb,const H *code,U &ip,U &at,int &cost,U budget) const {
    const U start=ip-3;
    const U table_pc=model==DV_ARK?0x6f617:model==DV_D3?0x5c02a:0x555c6;
    if(r[5]>=RAM-21 || audio_sp || r[3]!=(table_pc>>16) || r[4]!=H(table_pc))return 0;
    H *p=mem+r[5];
    U lo=p[2],hi=p[4],mid=p[6];
    if(p[3] || p[5] || p[7] || hi>1024 || lo>hi || mid!=(lo+hi)/2 || (p[1]&0x8000))return 0;
    const H *table=code+(table_pc-BOOT);
    const U bank=(table_pc>>16)<<10;
    U used=0;
    for(;;) {
        const U a=table[2*mid],b=table[2*mid+1];
        if(b&0x8000)break;
        const bool same=b==p[1],found=same && a==p[0];
        const bool upper=same?a<p[0]:b<p[1];
        const U left=upper?mid+1:lo,right=upper?hi:mid-1;
        if(!found && (left>right || right>1024))break;
        // Each additional pass first reloads both halves of the base.
        const U slots=(used?2:0)+(found?21:upper?(same?78:66):(same?79:71));
        if(slots>budget-used)break;
        used+=slots;
        r[1]=0;r[2]=2*mid;p[14]=H(a);p[15]=p[0];
        if(found) {
            r[3]=r[4]=a;sb=0;sr=bank|0x144;
            at=start+23;ip=start+95;cost=5;
            break;
        }
        p[16]=H(a);p[17]=H(b);p[18]=p[0];p[19]=p[1];
        p[2]=lo=left;p[4]=hi=right;
        p[6]=mid=(lo+hi)/2;
        p[20]=r[3]=r[4]=hi-lo;p[21]=0;
        sb=((lo+hi)&1)<<2;
        if(hi==lo) {
            sr=bank|0x144;at=start+92;ip=start+95;cost=4;
            break;
        }
        sr=bank|0x44;at=start+93;ip=start;cost=5;
        if(budget-used<23)break;
    }
    return used;
}

// The walk interrupt applies the same filter to each FIFO sample. Keep
// all 25 samples, the warm-up counter and the three signed rolling sums.
// The guest performs the subtractions before it adds the new readings.
__attribute__((noinline))
static U ark_window(U *r,H *mem,U &sr,U &sb,U left) {
    const U bp=r[5];
    if(bp>=RAM-51)return 0;
    H *p=mem+bp;
    const U base=p[0];
    if(!base || base+61>=bp || p[1])return 0;
    H *m=mem+base;
    const U count=m[52];
    if(count>50 || (count==50 && left<160))return 0;
    const bool full=count==50;
    if(full)sb=m[59]>>12;
    else m[52]=H(count+1);
    for(int i=0;i<3;i++) {
        H *sum=m+54+3*i;
        U v=pair(sum);
        if(full)v-=U(int16_t(sum[-1]));
        put_pair(sum,v+pair(p+50-2*i));
    }
    r[1]=0;r[2]=m[60];r[3]=m[61];r[4]=base+61;
    sr=UNSP_Z;
    return full?160:70;
}

// Each axis of the motion filter multiplies a signed delta by a
// percentage and calls the existing exact ratio helper. Reserve its
// worst-case cost before changing the stack. No timing or calibration
// constants are supplied by the host.
__attribute__((noinline))
U ark_axes(U *r,H *mem,U &sr,U &sb,U &ip,U left) const {
    const U bp=r[5];
    if(bp<25 || bp>=RAM-51 || r[0]!=bp-1 || audio_sp)return 0;
    H *p=mem+bp;
    const U base=p[0],gain=p[2];
    if(!base || p[1] || base+59>=bp-20 || gain>100)return 0;
    // 64 instructions plus <=128 setup and <=25 division iterations
    // at 27 instructions each. The divisor is always 100.
    U used=0;
    for(int i=0;i<3 && left-used>=867;i++) {
        const H val=mem[base+53+3*i];
        const U prev=U(int16_t(val));
        H *dst=p+50-2*i;
        const U product=(pair(dst)-prev)*gain;
        if(product==0x80000000u)break;
        p[18+2*i]=H(prev>>16);p[19+2*i]=val;p[39]=H(gain);
        p[-6]=H(0x100|(ip>>16));p[-5]=H(ip+43);
        put_pair(p-4,product);put_pair(p-2,100);
        r[0]=bp-7;sb=val>>12;
        used+=64+ark_ratio(r,mem,0,sb,left-used-64,draw.ratio);
        r[0]=bp-1;r[3]=val;r[4]=prev>>16;
        U lo=r[1]+val,hi=r[2]+r[4]+(lo>>16);
        sr=nzsc(0,r[2],r[4],hi);
        r[1]=dst[0]=H(lo);r[2]=dst[1]=H(hi);
        ip+=50;
    }
    return used;
}

// The two descriptor builders and the palette pass compute a row from
// the current bank number. Preserve the nested multiply's stack cells.
U ark_bank(U *r,H *mem,U &sr,U &sb,U ip,U left,unsigned index_type) {
    const bool last=index_type==2,first=index_type==0;
    const U small=model==DV_25;
    const U bp=r[5],src=last?64:first?3:6-small,offset=last?1:first?0:2;
    if(bp<8 || bp>=RAM-(last?65:25) || r[0]!=bp-1 || (last && left<39))return 0;
    H *p=mem+bp;
    const U index=p[last?0:first?9-small:25-2*small],base=p[src];
    if(index>1 || p[src+1] || base+321>=RAM)return 0;
    p[-7]=H(bp);p[-6]=H((sr&0xfcc0)|0x103);p[-5]=H(ip+13);
    p[-4]=321;p[-3]=0;p[-2]=H(index);p[-1]=0;
    r[1]=p[offset]=H(base+321*index);
    r[2]=p[offset+1]=0;r[3]=base;r[4]=p[offset+2]=0;
    sr=(sr&0xfc00)|UNSP_Z;sb=0;
    return last?39:37;
}

// Convert the palette descriptor's signed source adjustment, row
// address and colour count. Read the current header for every object.
static bool ark_palette_row(U *r,H *mem,U &sr,U &sb) {
    if(r[5]>=RAM-10)return false;
    H *p=mem+r[5];
    const U ptr=p[4],bank=p[1];
    if(!ptr || ptr+1>=r[5] || p[5] || p[2] || p[3]>=16 || bank+305>=RAM)return false;
    U bits=(((mem[ptr]>>11)+1)*2)&15;
    const H delta=H((mem[ptr+1]&255u)<<bits);
    put_pair(p+6,pair(p+6)+U(int16_t(delta)));
    p[8]=H(bank+16*p[3]+65);p[9]=0;
    r[2]=11;r[3]=bits;r[4]=p[10]=H(1u<<bits);
    sr=bits?0:UNSP_Z;sb=0;
    return true;
}

// The short positive division used for tile indices and percentages.
// The guest normalises both arguments before deciding how many bits
// are needed. A taken subtraction costs two extra instructions.
__attribute__((noinline))
static U ark_divide(U *r,H *mem,U &sr,U &sb,U &ip,U &at,U left) {
    const U bp=r[5];
    if(bp<5 || bp>=RAM-7 || r[0]!=bp-1)return 0;
    H *p=mem+bp;
    const U a=p[6],b=p[7];
    if(!b || (a|b)>=0x8000)return 0;
    const U ca=a?__builtin_clz(a)-16:16,cb=__builtin_clz(b)-16;
    const bool short_path=ca>cb;
    const U q=short_path?0:a/b;
    const U used=short_path?49:80+7*(cb-ca)+2*__builtin_popcount(q);
    if(used>left)return 0;
    p[0]=0;p[1]=H(cb);p[2]=H(ca);
    p[-4]=H((sr&0xfc00)|0x45);
    if(short_path) {
        p[-3]=H(ip+37);p[-2]=H(b);p[-1]=H(a);
        r[2]=cb;r[4]=b;at=ip+99;
    } else {
        p[-3]=H(ip+86);p[-2]=H((sr&0xfc00)|(ip>>16));p[-1]=H(ip+94);
        r[2]=0;r[4]=q;at=ip+106;
        sb=ca==cb?(sb<<2)&15:0;
    }
    r[0]=bp+5;r[1]=q;r[3]=0;r[5]=p[3];sr=p[4];
    ip=((sr&63)<<16)|p[5];
    return used;
}

// The motion interrupt squares all three axes, including the high
// halves of negative values. Reconstruct the final multiply's caller
// flags and the argument to the following magnitude calculation.
static bool ark_magnitude(U *r,H *mem,U &sr,U ip) {
    const U bp=r[5];
    if(bp<10 || bp>=RAM-51 || r[0]!=bp-3)return false;
    H *p=mem+bp;
    const U z=pair(p+46),y=pair(p+48),x=pair(p+50);
    const U a=z*z,b=y*y,ab=a+b,sum=ab+x*x;
    put_pair(p+24,a);put_pair(p+26,ab);
    p[-9]=H(bp);
    U flags=nzsc(sr,b>>16,a>>16,(b>>16)+(a>>16)+((H(a)+U(H(b)))>>16));
    p[-8]=H((nz(flags,x>>16)&0xffc0)|(ip>>16));p[-7]=H(ip+31);
    put_pair(p-6,x);put_pair(p-4,x);put_pair(p-2,sum);
    r[1]=H(sum);r[2]=sum>>16;r[3]=H(ab);r[4]=bp-1;
    sr&=0xfc00;
    return true;
}

// Update both history buffers, including the three-element rolling
// average and the 12-element min/max window. Only take this path for
// live, distinct buffers and a complete division within the slice.
__attribute__((noinline))
U ark_history(U *r,H *mem,U &sr,U &sb,U left) const {
    const U bp=r[5];
    if(bp<25 || bp>=RAM-24 || r[0]!=bp-1)return 0;
    H *p=mem+bp;
    const U base=p[20];
    if(!base || p[21] || base+38>=bp-20)return 0;
    H *m=mem+base;
    const U pos=m[27]&255,slot=m[26]>>8;
    if(pos>2 || slot>=12)return 0;
    U sum=0;
    for(int i=0;i<3;i++) {
        const U v=p[22+i];
        sum+=v&0x8000?65536-v:v;
    }
    const U total=pair(m+35)-U(int16_t(m[pos]))+U(int16_t(sum));
    if(total==0x80000000u)return 0;
    for(int i=0;i<3;i++) {
        const H v=p[7+2*i]=p[22+i];
        p[3+i]=p[8+2*i]=v&0x8000?H(-v):v;
    }
    p[15]=sum&0x8000?0xffff:0;p[16]=m[38]=H(sum);
    put_pair(m+35,total);
    p[-6]=H(0x100|(draw.history>>16));p[-5]=H(draw.history+114);
    put_pair(p-4,total);put_pair(p-2,3);
    r[0]=bp-7;
    U used=186+ark_ratio(r,mem,0,sb,left-186,draw.ratio);
    m[37]=H(r[1]);m[pos]=H(sum);m[3+slot]=H(r[1]);
    m[34]=m[3];m[25]&=255;
    r[0]=bp-1;r[2]=m[25];r[3]=base+25;r[4]=p[2]=1;
    sr=0;sb=0;
    return used;
}

// Length of the first column of a 16.16 transform. The program truncates
// the two squares separately, before adding. Its 64-bit multiply and
// right shift also leave the previous product on the guest stack.
__attribute__((noinline))
U ark_length(U *r,H *mem,U &sr,U &sb,U left,U entry) const {
    const bool second_pass=entry==draw.vector;
    const U arg=second_pass?54:model==DV_ARK?50:49;
    const U slot=second_pass?47:arg-7;
    const U axis=second_pass?117:118;
    const U bp=r[5];
    if(bp<20 || bp>=RAM-arg-1 || r[0]!=bp-1)return 0;
    H *p=mem+bp;
    const U base=p[arg];
    if(!base || p[arg+1] || base+axis+7>=bp-19)return 0;
    const H *m=mem+base;
    if(second_pass && (m[2]&64))return 0;
    const U x=pair(m+axis),y=pair(m+axis+2);
    auto extra=[](U v){return 18*bool(H(v))+19*bool(v>>16)+10*(v>>31);};
    const U slots=(second_pass?248:237)+extra(x)+extra(y);
    if(slots>left)return 0;
    auto square=[](U v){int64_t n=int32_t(v);return uint64_t(n*n);};
    const U first=U(square(x)>>16);
    const uint64_t second=square(y);
    const U sum=first+U(second>>16);
    H *v=p+(second_pass?1:4);
    put_pair(v,x);put_pair(v+2,y);put_pair(v+4,pair(m+axis+6));
    put_pair(p+(second_pass?31:arg-20),first);p[slot]=H(y);
    p[slot+1]=p[slot+2]=(y>>31)?0xffff:0;p[slot+3]=H(second);
    put_pair(p-15,U(second>>32));put_pair(p-17,U(second));
    p[-13]=H(bp);p[-12]=H(nz(1,H(y)));p[-11]=0;
    p[-10]=H(bp);p[-9]=H(nz(1,H(second)));p[-8]=H(entry+(second_pass?123:110));
    put_pair(p-7,U(second>>16));p[-5]=H(second>>32);p[-4]=0;p[-3]=16;
    put_pair(p-2,sum);r[0]=bp-3;r[1]=H(sum);r[2]=sum>>16;
    r[3]=H(first);r[4]=bp-1;
    sr=0;sb=y>>28;
    return slots;
}

// Pack the live priority, angle and scale attributes of one display
// object. The hardware flags and stack temporaries differ for negative,
// saturated and ordinary opacity values.
U ark_attributes(U *r,H *mem,U &sr,U &sb) const {
    const U diff=model!=DV_ARK;
    const U bp=r[5];
    if(bp>=RAM-51 || r[1]>65535)return 0;
    H *p=mem+bp;
    const U base=p[50-diff];
    if(!base || p[51-diff] || base+117>=bp)return 0;
    const H *m=mem+base;
    const U flags=m[2],layer=m[4];
    p[25]=H((p[25]&0xf000)|((r[1]&63)<<6)|((p[12]>>10)&63));
    U slots=142;
    for(int i=0;i<2;i++) {
        const H v=m[116+i];
        H *q=p+33-diff+4*i;
        if(v&0x8000) {q[3]=0;slots-=15;}
        else {
            q[0]=v;q[1]=256;q[2]=std::min<H>(v,256);
            q[3]=q[2]>>(2+i);slots+=v>256;
        }
    }
    p[28]=H((p[28]&0xff00)|(p[40-diff]<<2)|2);
    p[26]=H(((layer>>9)<<8)|(layer&255));
    const U prior=p[27];
    p[27]=H((prior&0xf003)|(p[36-diff]<<2)|0x200|((flags&8)<<7)|((flags&4)<<9));
    r[2]=11;r[3]=(flags&4)<<9;r[4]=p[27];
    sr=(prior&0x200?0:UNSP_Z)|(prior&0x8000?UNSP_N:0);
    sb=((flags&3)<<2)|((flags>>1)&3);
    return slots;
}

// The two actor passes and the menu share six transform channels.
// The menu raises BP by 96 and uses a five-word shorter header.
// On a moving channel, leave the original CALL and time argument live.
__attribute__((noinline))
U ark_channels(U *r,H *mem,U &sr,U &sb,const H *code,U &ip,U &at,int &cost,U left) const {
    const bool menu=ip==draw.channels[2],raised=menu || ip==draw.channels[0];
    const U sp=r[0],bp=sp+5;
    const U offset=model==DV_25?4:0,slot=menu?96:(raised?76:33)-offset;
    if(sp<32 || bp>=RAM-(menu?99:raised?79:34) || r[5]!=bp+(raised?slot:0) || audio_sp)return 0;
    const H *p=mem+bp;
    const H *src=p+slot;
    const U base=src[0];
    if(!base || src[1] || base+112>sp-31)return 0;
    const H *arg=p+((menu || offset)?slot+2:(raised?3:2));
    static constexpr U offsets[]={14,33,52,67,82,97};
    U used=0;
    for(unsigned i=0;i<6;i++) {
        const bool wide=i<2;
        const U ptr=base+offsets[i]-(menu?5:0),target=wide?draw.wide:draw.small;
        const U sub=target-(wide?0x169:0x170);
        const H *program=code+(sub-BOOT);
        U table=program[0x62]|(U(program[0x63]&63)<<16);
        const U setup=13+raised+(raised && i);
        if(left-used<setup+144 || table-BOOT>=PINNED/2-1 ||
           code[table-BOOT]!=H(sub+0x7c) || code[table-BOOT+1]!=((sub+0x7c)>>16))break;
        if(mem[ptr] && model==DV_ARK)break;
        ip+=16+(i>=(menu?4u:3u))+(raised?(i?4:2):0);
        sr=(sr&0xfc00)|1;
        mem[sp+1]=H(ptr);mem[sp+2]=0;mem[sp+3]=arg[0];mem[sp+4]=arg[1];
        r[5]=bp;
        if(mem[ptr]) {
            r[2]=arg[0];r[3]=arg[1];r[4]=sp+4;
            ip-=2;at=ip-1;cost=6;
            return used+setup-1;
        }
        mem[sp-1]=H(sr);mem[sp]=H(ip);
        r[0]=sp-2;cost=10;
        used+=setup+constant_channel(r,mem,code,target,wide,sb);
        r[0]=sp;
        at=target+(wide?138:139);
    }
    return used;
}

// Three passes over the live D-Ark scene list. Each pass checks the
// signed list length, finds record i (148 words), and tests its enable
// bit. Do not cache visibility. A previous pass can change a record.
__attribute__((noinline))
bool ark_walk(U *r,H *mem,U &sr,U &sb,U &ip,U &at,int &cost) const {
    const U frame=r[5],sp=r[0];
    if(frame>=RAM-49 || sp<7 || sp>=frame || audio_sp)return false;
    H *p=mem+frame;
    const U list=p[48],i=p[0];
    if(p[1] || p[49] || !list || list+17>=sp-6)return false;
    const U count=mem[list+14],base=mem[list+16],addr=base+148*i;
    if(count>=32768 || i>=count || mem[list+17] || !base || addr+2>=sp-6)return false;
    const bool first=ip==draw.walk[0],middle=ip==draw.walk[1];
    const U tmp=first?14:middle?21:27,out=first?2:middle?4:8;
    const U next=ip+(middle?62:64);
    p[tmp]=0;p[tmp+1]=H(count);p[tmp+2]=H(i);p[tmp+3]=0;
    p[tmp+4]=H(base);p[tmp+5]=0;
    mem[sp]=0;mem[sp-1]=H(i);mem[sp-2]=0;mem[sp-3]=148;
    mem[sp-4]=H(next-16);mem[sp-5]=H(UNSP_Z|(ip>>16));mem[sp-6]=H(frame);
    r[1]=p[out]=H(addr);r[2]=p[out+1]=0;
    r[3]=addr+2;r[4]=mem[addr+2]&1;sb=0;
    sr=nzsc(0,r[4],65535,r[4]+65536);
    at=next-1;cost=r[4]?2:4;
    ip=next+(r[4]?0:first?24:middle?21:40);
    return true;
}

// D-Ark descriptor allocation. The program walks a 16-bit occupancy map.
// Read the actual bit table from pinned program memory. A rejected slot
// runs the increment and back edge too. Leave the first free slot to the
// original code if its reservation cannot fit this slice.
__attribute__((noinline))
unsigned ark_slots(U *r,H *mem,U &sr,U &sb,const H *code,
                          U &ip,U &at,int &cost,unsigned left) {
    if(r[5]>=RAM-21)return 0;
    H *p=mem+r[5];
    const U addr=p[2],limit=p[1];
    if(!addr || addr>=r[5] || p[3] || p[0]>1 || limit>16)return 0;
    U used=0;
    H *tmp=p+(model==DV_25?17:19);
    const U base=(model==DV_D3?0x5f0d4:model==DV_25?0x5898e:0x6ff64)+16*p[0];
    const U flags=mem[addr],bank=base>>16;
    for(U i=p[4];i<limit && left-used>=42;i++) {
        const U mask=code[base+i-BOOT];
        if(!(flags&mask)) {
            if(left-used<72)break;
            tmp[0]=H(i);tmp[1]=0;tmp[2]=H(flags);
            r[1]=bank;r[2]=addr;r[3]=sb=0;
            mem[addr]=r[4]=flags|mask;
            sr=UNSP_Z; // Last flag-setting load was the zero high word.
            at=ip+77;ip+=78;cost=6;
            return used+72;
        }
        tmp[0]=H(flags);tmp[1]=0;tmp[2]=H(i);
        r[1]=bank;r[2]=H(base+i);r[3]=mask;
        r[4]=p[4]=H(i+1);sb=0;
        sr=nzsc(bank<<10,i,1,i+1);
        at=ip+(model==DV_25?0xa7:0xaf);cost=5;
        used+=42;
    }
    return used;
}

// Several display routines use this same forward copy with different BP
// windows and scratch offsets. Work on complete iterations only. Each
// instruction in the BP adjustments and loop branches counts. Never
// touch a descriptor, a scratch word or a peripheral through either
// pointer. In particular, sources can be above this stack frame.
__attribute__((noinline))
unsigned ark_copy(U *r,H *mem,U &sr,U &ip,U &at,int &cost,unsigned left) const {
    const bool desc=ip==draw.ark_desc,map=ip==draw.ark_map;
    const U adjust=ip==draw.ark_xy?65u:ip==draw.ark_pose?73u:0u;
    const U offset=desc?8:map?52:0;
    const U scratch=desc?19:map?83:adjust?83-adjust:8;
    const U stride=adjust?37:map?35:33;
    if(r[5]<adjust || r[5]>=RAM-scratch)return 0;
    H *p=mem+r[5]+offset;
    H *q=p+(desc?3:2);
    const U i=q[2],count=q[4];
    if(q[1] || q[3] || q[5] || !count || count>16 || i>16 || p[1]>63)return 0;
    // At the two raised-BP entries the first ADD BP has already run.
    U n=std::min<U>(count,(left+bool(adjust))/stride);
    if(!n)return 0;
    const U src=p[0]+(U(p[1])<<16)+i,dst=q[0]+i;
    const U first=r[5]+offset,last=r[5]+scratch;
    if(!dst || dst+n>RAM || (dst<=last && dst+n>first))return 0;
    const H *words;
    if(src && src+n<=RAM && (src+n<=first || src>last))words=mem+src;
    else if(src-BOOT<=PINNED/2-n)words=reinterpret_cast<const H *>(boot)+(src-BOOT);
    else return 0;
    for(U j=0;j<n;j++)mem[dst+j]=words[j];
    mem[last]=mem[dst+n-1];
    r[1]=q[2]=H(i+n);r[2]=0;r[3]=r[4]=q[4]=H(count-n);
    sr=nzsc(0,count-n,0xffff,count-n+0x10000);
    r[5]-=adjust;
    ip-=adjust?2:0;
    at=ip+(adjust?40:stride-1);cost=count==n?2:4;
    if(count==n)ip=at+1;
    return n*stride-bool(adjust);
}

// Form the tile offset immediately before the existing object emitter.
// Preserve the signed multiply's full stack footprint, including the
// caller's saved flags. Use a normal cartridge read, even for a cache hit.
template<bool turn=false>
__attribute__((noinline))
bool ark_tile(U *r,H *mem,U &sr,U ip) {
    constexpr U tail=turn?13:0,lists=turn?6:0;
    const U frame=r[5],sp=r[0];
    if(sp<7 || sp>=frame || frame>=RAM-(39+tail) || audio_sp)return false;
    H *p=mem+frame;
    const U obj=p[38 + tail],addr=p[0]|(U(p[1])<<16);
    if(p[39 + tail] || obj<frame+40+tail || obj>=RAM-7 || addr<BOOT || addr>=0x400000)return false;
    p[28 + tail]=mem[obj+6];p[29 + tail]=mem[obj+7];
    const U v=read16(addr),bank=(addr>>16)<<10;
    mem[sp]=p[9 + lists];mem[sp-1]=p[8 + lists];mem[sp-2]=0;mem[sp-3]=H(v);
    mem[sp-4]=H(ip+21);mem[sp-5]=H(nz(bank,p[9 + lists])|(ip>>16));mem[sp-6]=H(frame);
    const U product=v*(p[8 + lists]|(U(p[9 + lists])<<16));
    r[1]=H(product);r[2]=product>>16;r[3]=r[4]=0;
    sr=nzsc(bank,sp-4,4,sp);
    return true;
}

// The per-frame clear is a 32-word guest array, not the display buffer.
// Keep both pointer words, the stack and all peripheral ranges out of it.
unsigned ark_clear(U *r,H *mem,U &sr,U &sb,unsigned left) {
    const U src=model==DV_D3?0x1336:0x1348;
    if(r[5]>=RAM || r[5]<=src+1 || mem[r[5]]>=32 || mem[src+1])return 0;
    U base=mem[src],i=mem[r[5]],n=std::min<U>(32-i,left/19);
    if(!n || !base || base+32>r[5] || (base<=src+1 && base+32>src))return 0;
    memset(mem+base+i,0,n*sizeof(H));
    r[1]=r[3]=sb=0;r[2]=src;r[4]=mem[r[5]]=H(i+n);
    sr=nzsc(0,i+n-1,1,i+n);
    return n*19;
}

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
template<bool turn=false>
unsigned emit_object(U *r,H *mem,U &sr,U &sb) {
    constexpr U tail=turn?13:0,lists=turn?6:0,object=turn?8:0;
    U frame=r[5];
    if(frame>=RAM-(39+tail) || (r[1]|r[2])>65535)return 0;
    H *bp=mem+frame;
    U desc=bp[38 + tail],main=bp[10 + lists],ext=bp[12 + lists];
    if(bp[39 + tail] || desc<frame+40+tail || desc>=RAM-13 || bp[11 + lists] || bp[13 + lists] ||
       !main || main+4>frame || !ext || ext>=frame)return 0;
    U src=(bp[0]|(U(bp[1])<<16))+3;
    if(src<BOOT || src>=0x400000)return 0;
    U attr=read16(src),flags=mem[desc+11],fx=mem[desc+13];
    U addr=(r[1]|(r[2]<<16))+(bp[28 + tail]|(U(bp[29 + tail])<<16));
    r[1]=H(addr);
    bp[21 + object]=bp[19 + object]=H(addr>>3);bp[20 + object]=H(addr>>19);
    bp[22 + object]=(bp[17 + object]&1023)|(flags<<10);
    bp[23 + object]=(bp[18 + object]&1023)|((flags>>6)<<10);
    bp[30 + tail]=(attr&0x8fff)|(flags&0x3000);
    const bool blend=((fx>>2)&127)<=63;
    bp[31 + tail]=blend;
    bp[24 + object]=(bp[30 + tail]&0x30f3)|(blend<<14)|((fx&3)<<2)|
           ((bp[7]&15)<<8)|((((bp[7]>>8)-1u)>>1)<<15);
    bp[25 + object]=(bp[20 + object]&127)|(((fx>>2)&63)<<8)|(flags&0xc000);
    memcpy(mem+main,bp+21+object,4*sizeof(H));
    mem[ext]=bp[25 + object];bp[10 + lists]+=4;bp[12 + lists]++;
    r[2]=bp[25 + object];r[3]=ext+1;r[4]=0;sr=(sr&63)|UNSP_Z;sb=0;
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

// Leading zeros of four limbs. Earlier zero words leave 15 in R2,
// except when the first high bit terminates before the first count.
static unsigned normalise64(U *r,H *bp) {
    bp[0]=r[5];
    for(unsigned i=0;i<4;i++) {
        U v=r[4]=bp[6-i];
        if(v&0x8000) {r[1]=i*16;return 9+i*7;}
        r[2]=__builtin_clz((v<<1)|1u)-16;
        if(v || i==3) {
            r[1]=1+i*16+r[2];
            return i==3?32:13+i*7;
        }
    }
    return 0;
}

// Positive 64-bit scale factors. Both calls to the normalization helper
// write a stack frame. A zero quotient can return immediately. For all
// other results stop at the guest comparison, before any shift or divide.
// The caller already checked the entire routine, helper and slice length.
__attribute__((noinline))
static unsigned ark_scale64(U *r,H *mem,U &sr,U &ip,U &at,int &cost) {
    if(r[5]<12 || r[5]>=RAM-13 || r[0]+1!=r[5])return 0;
    const U sp=r[5]+3;
    H *p=mem+sp;
    if((p[6]|p[10])&0x8000)return 0;
    U tests=1;
    while(tests<=4 && !p[11-tests])++tests;
    if(tests>4)return 0;
    p[-3]=0;
    memcpy(p-7,p+3,8);
    U slots=34+3*tests+normalise64(r,p-10);
    p[-1]=H(r[1]);
    // The second PUSH occupies the scratch area of the first call.
    memcpy(p-11,p+7,8);
    p[-12]=H(ip+80);
    p[-13]=H(nz((sr&0xfc00)|UNSP_C|((p[11-tests]&0x8000)>>8)|(ip>>16),p[7]));
    slots+=normalise64(r,p-14);
    p[-2]=H(r[1]);
    if(p[-1]>p[-2]) {
        r[1]=r[2]=r[3]=r[4]=0;
        r[5]=p[0];r[0]=sp+2;sr=p[1];
        at=ip+241;ip=((sr&63)<<16)|p[2];cost=8;
        return slots+9;
    }
    r[1]=r[4]=p[-1];r[3]=p[-2];r[0]=sp-4;
    const U rhs=r[3]^65535;
    sr=nzsc(sr,r[4],rhs,r[4]+rhs+1);
    at=ip+0xc1;ip+=0xc4;cost=4;
    return slots;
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

// D-Ark's display-list builder repeatedly divides coordinates and scale
// factors. Cover the common multi-bit path only. Account for the two
// normalisations, the signed branches and each comparison exactly as
// the instruction loop does. Never write a partial result at a slice boundary.
static unsigned ark_ratio(U *r,H *mem,U sr,U &sb,unsigned left,U entry=0x60140) {
    if(r[0]<17 || r[0]>=RAM-6)return 0;
    H *sp=mem+r[0];
    U a=pair(sp+3),b=pair(sp+5);
    bool na=a>>31,nb=b>>31;
    if(na)a=0u-a;
    if(nb)b=0u-b;
    if(!b || ((a|b)&0x80000000u))return 0;
    unsigned ca=a?__builtin_clz(a):32,cb=__builtin_clz(b);
    auto norm_cost=[](U v){return v>>16?13u:v&0x8000?16u:18u;};
    unsigned base=norm_cost(a)+norm_cost(b)-3*(b>=65536)+6*(na+nb)+4*(na!=nb);
    if(ca>=cb) {
        // Quotient magnitude at most one. These calls return from the
        // normalisation path and never enter the shift/divide routine.
        U hi=a>>16,other=b>>16;
        unsigned used=47+base+(ca!=cb?0:hi==other?13:hi<other?10:11);
        if(used>left)return 0;
        sp[-10]=H(r[0]-3);
        sp[-9]=H(nz((sr&0xfc00)|(entry>>16)|UNSP_C|(!other && (b&0x8000)?UNSP_S:0),b));
        sp[-8]=H(entry+58);
        put_pair(sp-7,b);put_pair(sp-5,a);
        sp[-3]=na!=nb?0x8000:0;sp[-2]=H(cb);sp[-1]=H(ca);sp[0]=H(r[5]);
        if(na)put_pair(sp+3,a);
        if(nb)put_pair(sp+5,b);
        U result=a<b?0:na==nb?1:~0u;
        r[1]=H(result);r[2]=result>>16;r[3]=sp[-3];r[4]=ca==cb?other:ca;
        return used;
    }
    unsigned shift=cb-ca;
    unsigned used=82+base;
    if(used+19*(shift+1)>left)return 0;
    U den=b<<shift,rem=a,q=0;
    for(unsigned i=0;i<=shift;i++) {
        bool equal_high=(rem>>16)==(den>>16),take=rem>=den;
        used+=equal_high?(take?27u:22u):(take?25u:19u);
        if(take)rem-=den;
        q=(q<<1)|take;
        rem<<=1;
    }
    if(used>left)return 0;
    // Even the invalidated stack cells are visible to later guest code.
    put_pair(sp-13,q);
    sp[-11]=H(r[0]-3);sp[-10]=H((sr&0xfc00)|0x100|(entry>>16));sp[-9]=H(entry+146);
    put_pair(sp-8,a);put_pair(sp-6,den);sp[-4]=0xffff;
    sp[-3]=na!=nb?0x8000:0;sp[-2]=H(cb);sp[-1]=H(ca);sp[0]=H(r[5]);
    if(na)put_pair(sp+3,a);
    if(nb)put_pair(sp+5,b);
    U result=na!=nb?0u-q:q;
    r[1]=H(result);r[2]=result>>16;r[3]=sp[-3];r[4]=0xffff;
    sb=(den>>29)<<1;
    return used;
}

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
template<bool turn=false>
bool prepare_effect(U *r,H *mem,U &sr,U &sb,U tmp) {
    constexpr U tail=turn?13:0;
    const U frame=r[5];
    if(frame>=RAM-(39+tail) || !tmp || tmp+3>=frame)return false;
    const H *bp=mem+frame;
    U desc=bp[38 + tail],src=bp[0]|(U(bp[1])<<16);
    if(bp[39 + tail] || desc<frame+40+tail || desc>=RAM-14 || src<BOOT || src>=0x3ffffd)return false;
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

#include "digivice_ark.inc"
#include "digivice_selector.inc"
