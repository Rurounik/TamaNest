// SPDX-License-Identifier: GPL-3.0-or-later
// All three cartridges use the same 4 kHz counter. The main loop samples the
// start, measures work, then asks the ordinary delay subroutine for
// the unused part of its own period. A late start otherwise becomes
// a permanent phase shift. Carry a bounded amount of that debt across
// consecutive periods. Never edit the timer, DAC time or animation waits.
struct FrameClock {
    bool verified=false,contact=false,locked=false,armed=false;
    // Absolute PC of the measured-work call and the native wait period.
    U measure=0, long_call=0;
    H period=200;
    H expected=0,bp=0,stamp=0,credit=0;
    unsigned periods=0,repaid=0,overruns=0,turns=0,limited=0;
    void clear() {locked=armed=false;credit=0;}
    void observe(H start,U base) {
        const H late=H(start-expected);
        // Ignore backwards steps and multi-frame stalls. Never repay
        // more than four milliseconds in one period. No early frames
        // can borrow time from a future period.
        const U debt=locked && late<period?std::min<U>(late,80):0;
        expected=H(start+period-debt);
        credit=H(std::min<U>(debt,16));
        bp=H(base);stamp=start;locked=armed=true;
        ++periods;
        if(debt>=16)++overruns;
    }
    void settle(H *mem,U sp,U base) {
        if(!armed)return;
        armed=false;
        if(base!=bp || base>=RAM-12 || !sp || sp>=RAM-1 || sp+2!=base ||
           mem[base+9]!=stamp || mem[base+11]!=period || mem[base+12]>=period ||
           mem[sp+1]+mem[base+12]!=period) {clear();return;}
        // Only the measured idle tail of this frame may be shortened.
        // Retain at least one tick and the original call/return sequence.
        U ticks=std::min<U>(credit,mem[sp+1]-1u);
        mem[sp+1]-=ticks;repaid+=ticks;
    }
};
FrameClock pace;
unsigned burst=0;
bool accelerated() const {return pace.verified && !pace.contact;}
void frame_call(U ip,const U *r) {
    if(!pace.verified || pace.contact || audio_sp || cpu.m_core->m_irq ||
       !(reg(0x7a00)&0x2000)) {pace.clear();return;}
    U bp=r[5],sp=r[0];
    if(ip==pace.measure) {
        if(bp<4 || bp>=RAM-12 || sp!=bp-3 || ram[bp+11]!=pace.period ||
           ram[sp+1]!=ram[bp+10] || ram[sp+2]!=ram[bp+9]) {pace.clear();return;}
        pace.observe(ram[bp+9],bp);
    } else pace.settle(ram,sp,bp);
}
