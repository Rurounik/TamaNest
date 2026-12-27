// Sample voices. Consume the data of the open cartridge only. The sound
// unit gives word addresses, while the small SPI read cache uses bytes.
void key_on(H mask) {
    for(unsigned ch=0;ch<16;ch++) if(mask&(1u<<ch)) {
        Voice &v=state->voices[ch];
        v={};
        const H *r=&reg(0x7c00+16*ch);
        U start=(U(r[1]&63)<<16)+r[0];
        const bool packed=(r[1]&0x8000)!=0;
        U header=start-(packed?21:20);
        if(header<BOOT || word(header)!=0x5053 || word(header+1)!=0x3246) continue;
        U hz=word(header+8),length=word(header+10)|(U(word(header+11))<<16);
        if(hz<4000 || hz>48000 || !length || length>0x200000) continue;
        if(packed && (word(header+16)&255)!=0x55) continue;
        v.addr=start;v.rate=hz;v.words=length-(packed?1:0);
        v.packed=packed;
        v.value=v.prev=int(word(header+20))-32768;
        v.volume=r[3]&127;
        if(!packed) {v.addr++;v.words--;}
        reg(0x7b8f)|=1u<<ch;
    }
}
void next_sample(Voice &v) {
    v.prev=v.value;
    if(!v.part) {
        if(!v.words) {v.rate=0;return;}
        v.data=word(v.addr++);v.words--;
        if(v.data==0xffff) {v.rate=0;return;}
    }
    if(!v.packed) {v.value=int(v.data)-32768;return;}
    // Standard IMA differential PCM, low nibble first.
    static constexpr int8_t adjust[]={-1,-1,-1,-1,2,4,6,8};
    static constexpr int steps[]={
        7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,
        50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,
        253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,
        1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,
        3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,
        10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,
        27086,29794,32767};
    int nibble=(v.data>>(4*v.part))&15;
    v.part=(v.part+1)&3;
    int step=steps[v.index];
    int delta=(step>>3)+((nibble&4)?step:0)+((nibble&2)?step>>1:0)+((nibble&1)?step>>2:0);
    v.value=std::clamp(v.value+((nibble&8)?-delta:delta),-32768,32767);
    v.index=std::clamp(v.index+adjust[nibble&7],0,88);
}
// An IRQ can still own the cartridge bank at the 20 ms DAC deadline.
// Preserve the other voices and their exact sample positions until the
// missing channel arrives. Guest time, inputs and SPU playback proceed
// normally. Only CPU1 uses this scratch. On allocation failure keep
// the synchronous mixer, including its normal gap accounting.
static constexpr unsigned max_late=640;
int *mix_tail=nullptr;
unsigned held_mix=0,missing[2]={},recovered=0;
bool audible_tail=false;
static void output_mix(const int *mono,unsigned count,void (*emit)(int16_t)) {
    if(emit)for(unsigned j=0;j<count;++j)emit((int16_t)std::clamp(mono[j],-32768,32767));
}
void resolve_mix(unsigned next,void (*emit)(int16_t)) {
    for(unsigned i=0;i<2;i++)if(missing[i] && active(i)) {
        const auto &v=dac[i];
        unsigned k=std::min<U>(missing[i],v.head-v.tail);
        if(k) {
            add_stream(i,mix_tail+held_mix-missing[i],k);
            recovered+=k;
            missing[i]-=k;
        }
    }
    if((missing[0] || missing[1]) && next<=max_late-held_mix &&
       audible_tail==bool(emit) && sounding())return;
    // Bound the delay even if the cartridge never unmasks the IRQ.
    // Account for any real shortage. Keep other channels in order.
    for(unsigned i=0;i<2;i++) {
        stream_gap[i]+=missing[i];
        missing[i]=0;
    }
    if(audible_tail)output_mix(mix_tail,held_mix,emit);
    held_mix=0;
}
void mix(unsigned n,void (*emit)(int16_t)) {
    if(held_mix)resolve_mix(n,emit);
    while(n && sounding()) {
        int mono[64]={};
        unsigned count=std::min(n,64u);n-=count;
        // Each voice changes only its own bit during this block.
        for(U bits=reg(0x7b8f);bits;bits&=bits-1) {
            unsigned ch=__builtin_ctz(bits);
            Voice &v=state->voices[ch];
            for(unsigned i=0;i<count && v.rate;i++) {
                int value=v.prev+((v.value-v.prev)*int(v.phase>>5))/1000;
                mono[i]+=(value*int(v.volume))>>7;
                v.phase+=v.rate;
                while(v.phase>=32000 && v.rate) {v.phase-=32000;next_sample(v);}
            }
            if(!v.rate) reg(0x7b8f)&=~(1u<<ch);
        }
        if(!held_mix && !dac[0].request && !dac[1].request) {
            add_stream(0,mono,count);add_stream(1,mono,count);
        } else {
            // Only wait for a started DAC with a real pending transfer.
            // Never borrow from the next cue or delay a power-on test.
            for(unsigned i=0;i<2;i++) {
                const auto &v=dac[i];
                unsigned take=count;
                if(mix_tail && v.request && v.head && active(i) &&
                   n+count<=max_late-held_mix) {
                    take=std::min<U>(count,v.head-v.tail);
                    missing[i]+=count-take;
                }
                if(take)add_stream(i,mono,take);
            }
            if(missing[0] || missing[1]) {
                memcpy(mix_tail+held_mix,mono,count*sizeof(int));
                held_mix+=count;
                audible_tail=bool(emit);
                continue;
            }
        }
        output_mix(mono,count,emit);
    }
}
