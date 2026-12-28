// SPDX-License-Identifier: GPL-3.0-or-later
// Two independently clocked 16 kHz streaming DACs in addition to the
// original SPU. Let the guest start, loop, stop and refill its own streams.
struct Dac {
    U us=0,head=0,tail=0;
    bool request=false;
    int last=0;
    H samples[640]{};
    void reset() {
        us=head=tail=0;last=0;request=false;
    }
};
Dac dac[2];
U stream_gap[2]={}; // missing 32 kHz samples, excluding the startup transfer
// The 25th returns from the hardware IRQ into a software callback, with
// the suspended PC still on the stack. Preserve the shift register until
// the final RETF, even if that callback crosses an emulator slice or save.
U audio_sp=0,audio_flags=0;
void restore_audio_context() {
    auto &s=*cpu.m_core;
    if(audio_sp && s.m_r[0]==audio_sp && !s.m_irq) {
        s.m_sb=audio_flags&15;s.m_fir_move=(audio_flags>>4)&1;
        s.m_aq=(audio_flags>>5)&1;
        audio_sp=audio_flags=0;
    }
}
U decoder[2]={},packets[2]={};
StreamTransform *transform=nullptr;
static constexpr U stride=0x56d;
bool active(unsigned i) const {return reg(0x78f0+8*i)&0x4000;}
bool sounding() const {return reg(0x7b8f)||active(0)||active(1);}

void clock_dac(U us) {
    for(unsigned i=0;i<2;i++) {
        if(!active(i))continue;
        Dac &d=dac[i];
        d.us=std::min<U>(d.us+std::min<U>(us,80000u),40000u);
        if(d.us>=20000)d.request=true;
    }
}
void refill() {
    // The banked copy cannot be interrupted while it owns the window.
    auto &s=*cpu.m_core;
    if(audio_sp || reg(0x7810)!=1 || !s.m_pri || s.m_divq_bit!=~0u)return;
    unsigned flags=0;
    for(unsigned i=0;i<2;i++) {
        Dac &d=dac[i];
        if(!d.request || !active(i))continue;
        const U base=0x1d1+stride*i;
        H &cursor=ram[0x455+stride*i];
        if(cursor!=base && cursor!=base+320)continue;
        // Snapshot before IRQ0 reuses the working buffer. The IRQ routine
        // transfers the final eight samples and flips the double buffer.
        // Keep the tail of the previous packet on non-integral host ticks.
        H *pending_samples=d.samples+(d.head%1280)/2;
        // On the initial transfer the guest has not filled either half yet.
        // Its RAM can still contain the power-on test pattern.
        if(!ram[0x459+stride*i] && !ram[0x45a+stride*i] && ram[0x45b+stride*i]==1)
            std::fill_n(pending_samples,320,H(0));
        else memcpy(pending_samples,ram+cursor,320*sizeof(H));
        d.head+=640;
        if(d.head-d.tail>1280)d.tail=d.head-1280;
        if(d.tail>=1280) {d.tail-=1280;d.head-=1280;}
        cursor+=312;
        flags|=16u<<i;
        d.us-=20000;d.request=false;
    }
    if(flags) {
        reg(0x78a0)=(reg(0x78a0)&~0x30u)|flags;
        audio_flags=s.m_sb|(s.m_fir_move<<4)|(s.m_aq<<5);
        audio_sp=s.m_r[0];
        cpu.trigger_irq(0);
    }
}
void add_stream(unsigned i,int *mono,unsigned count) {
    Dac &d=dac[i];
    if(!active(i))return;
    const U queued=d.head-d.tail;
    if(d.head && queued<count)stream_gap[i]+=count-queued;
    const U take=std::min<U>(count,queued);
    if(!take)return;
    // One source word produces two output samples. Keep signed
    // division (including rounding towards zero), odd boundaries and
    // the previous value across short slices and wrap.
    unsigned pos=d.tail%1280,j=0;
    if(take && (pos&1)) {
        d.last=int16_t(d.samples[pos>>1]);
        mono[j++]+=d.last/2;
        if(++pos==1280)pos=0;
    }
    while(j+1<take) {
        int v=int16_t(d.samples[pos>>1]);
        mono[j++]+=(v+d.last)/4;
        mono[j++]+=v/2;
        d.last=v;
        pos+=2;
        if(pos==1280)pos=0;
    }
    if(j<take) {
        int v=int16_t(d.samples[pos>>1]);
        mono[j]+=(v+d.last)/4;
        d.last=v;
    }
    d.tail+=take;
}
// Replace only a verified transform call. Source, destination, bit marker,
// noise history and overlap stay in guest memory across saves.
bool decode_packet(U ip,const H *code) {
    if(!transform || (ip!=decoder[0] && ip!=decoder[1]))return false;
    const unsigned i=ip==decoder[1],offset=stride*i;
    H *r=ram+offset;
    U src=r[0x454],dst=r[0x45c];
    if((src!=0x1a4+offset && src!=0x1a5+offset) ||
       (dst!=0x1d1+offset && dst!=0x311+offset) ||
       r[0x46b]!=20 || r[0x464]!=320 || r[0x466]!=320)return false;
    if(!transform->decode(code,ram+src,ram+dst,r+0x475,r+0x467))return false;
    ++packets[i];
    r[0x454]+=20;r[0x45c]+=320;
    r[0x46d]=ram[src+19]&1;
    auto &s=*cpu.m_core;
    s.m_fir_move=0;
    s.m_r[2]=0;s.m_r[3]=ram[dst+319];s.m_r[4]=dst+320;
    cpu.add_lpc(58); // leave the final result load and RETF to the CPU
    return true;
}

// An R31 save made while music was requested may have an unconsumed
// packet from the wrong bank. Rebuild that first packet in memory only,
// after verifying the original stream position and header.
void restore_legacy_streams() {
    for(unsigned i=0;i<2;i++) {
        if(!active(i))continue;
        H *r=ram+stride*i;
        if(r[0x459] || r[0x45a] || r[0x45b]!=1 || r[0x460]>7 || !r[0x460])continue;
        const U end=(U(r[0x460])<<21)|(U(r[0x453]&31)<<16)|r[0x452];
        if(end<BOOT+47 || word(end-45)!=16000)continue;
        const U bytes=word(end-47)|(U(word(end-46))<<16);
        if(bytes<42 || (bytes-2)%40 || bytes>DV_BYTES-2*(end-45-BOOT))continue;
        for(unsigned j=0;j<45;j++)r[0x1a4+j]=word(end-45+j);
        r[0x454]=H(0x1a5+stride*i);
        r[0x457]=H(bytes/2);r[0x458]=H(bytes>>17);
        r[0x462]=16000;r[0x463]=7000;r[0x464]=320;r[0x465]=14;r[0x466]=320;
        std::fill_n(r+0x467,4,H(1));
        r[0x46b]=20;
        std::fill_n(r+0x475,160,H(0));
    }
}
