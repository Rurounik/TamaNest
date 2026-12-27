// SPDX-License-Identifier: GPL-3.0-or-later
// Tamagotchi nano Colorful Blue Lock. GP3X SPI execution, 128x128 LCD.
// The mask, pin assignments and display offsets of the GPCE4 are not used.
#include "nano.h"
#include "romstore.h"
#include "unsp.h"
#include <algorithm>
#include <new>
#include <type_traits>

namespace {
using U=uint32_t;
using H=uint16_t;
using B=uint8_t;
constexpr U PAGE=65536, RAM=4096, SIDE=NANO_SIDE, ENTRY=0x2049b5;
constexpr U BODY=0x0190f897; // all bytes before the four player sectors
constexpr U PERIOD=15625, HALF=500000, PWM=500;
// Level 6 runs in half-millisecond slices. Budget the guest's instruction
// cycles, including accelerated code, independently of host throughput.
constexpr int QUANTUM=NANO_EXEC_HZ/2000;
#ifndef NANO_REFERENCE
// A 32-byte negative filter for the switch in nano_fast.inc. A hit
// still needs the full PC, image and operand checks in the helper.
struct FastSites {
    U bits[8]{};
    static constexpr U index(U pc){return (pc^(pc>>7))&255;}
    constexpr FastSites(){
        for(U pc:{0x207ca1,0x210c5f,0x210a57,0x20ec9e,0x20ee79,0x20f124,0x20eed8,
                  0x2018f8,0x201ce7,0x10,0x2056f3,0x2056c6,0x20ee3e,
                  0x20ede2,0x20ed66,0x20f04b,0x20ef98}) {
            U i=index(pc);
            bits[i>>5]|=1u<<(i&31);
        }
    }
    bool possible(U pc) const {
        U i=index(pc);
        return (bits[i>>5]>>(i&31))&1;
    }
};
constexpr FastSites sites{};
#endif
constexpr U MAGIC=0x314c424e;
U hash(const void *bytes,size_t size,U h=2166136261u) {
    const B *p=static_cast<const B *>(bytes);
    while(size--)h=(h^*p++)*16777619u;
    return h;
}
struct Panel {
    H x,y,left,top,right,bottom,hi;
    B cmd,count,partial,visible;
    H pixels[SIDE*SIDE];
    void command(B v) {
        cmd=v;count=partial=0;
        if(v==0x28 || v==0x10)visible=0;
        if(v==0x29)visible=1;
        if(v==0x2c){x=left;y=top;}
    }
    void pixel(H v) {
        // CASET 2..129 and RASET 1..128, RGB565, most significant byte first.
        if(U(x-2)<SIDE && U(y-1)<SIDE)pixels[(y-1)*SIDE+x-2]=v;
        if(++x>right){x=left;if(++y>bottom)y=top;}
    }
    void data(B v) {
        if(cmd==0x2c) {
            if(partial)pixel(H(hi|v));else hi=H(v)<<8;
            partial^=1;
        } else if((cmd==0x2a || cmd==0x2b) && count<4) {
            H &pos=cmd==0x2a?(count<2?left:right):(count<2?top:bottom);
            pos=(count&1)?H((pos&0xff00)|v):H(v)<<8;
            ++count;
        }
    }
};
struct Spi {
    U addr,bytes,rd,wr;
    B fifo[16],cmd,enable;
    void select(){addr=bytes=0;}
    void send(SparseRom &rom,B b) {
        B value=0;
        if(!bytes) {
            cmd=b;
            if(cmd==6)enable=1;
            if(cmd==4)enable=0;
        } else if(cmd==5)value=enable?2:0;
        else if(bytes<=3) {
            addr=((addr<<8)|b)&(NANO_BYTES-1);
            if(bytes==3 && cmd==0x20 && enable) {rom.erase_sector(addr);enable=0;}
        } else if(cmd==2 && enable) {
            rom.program_byte(addr,b);
            addr=(addr&~255u)|((addr+1)&255u);
        } else if(cmd==3 || ((cmd==0xbb || cmd==0x0b) && bytes>4)) {
            value=rom.read8(addr++&(NANO_BYTES-1));
        }
        fifo[wr++&15]=value;
        ++bytes;
    }
};
// The snapshot contains no host pointers. In particular a resume in the
// middle of a page write also restores chip select and the receive FIFO.
struct State {
    unsp_device::internal_unsp_state cpu;
    H ram[RAM],io[256];
    Spi spi;
    U phase,subtick,stall;
    B sleeping,dirty,quiet,shutdown;
    Panel display;
};
struct Header {U magic,version,body,bytes,digest;};
static_assert(std::is_trivially_copyable_v<State>);
}

struct Nano final : UnspBus {
    unsp_20_device cpu;
    State s{};
    SparseRom rom;
    void *(*allocate)(size_t);
    void (*release)(void *);
    unsigned keys=0,scans=0;  // host observation only, never serialized
    bool changed=true;
    // Host-only damage since the last successful copy to the mailbox.
    // The panel registers and pixels in State retain their original layout.
    U x0=0,y0=0,x1=SIDE,y1=SIDE;
    void mark_window() {
        const auto &d=s.display;
        if(d.left<2 || d.top<1 || d.right>=SIDE+2 || d.bottom>=SIDE+1 ||
           d.left>d.right || d.top>d.bottom) {
            x0=y0=0;x1=y1=SIDE;
            return;
        }
        x0=std::min(x0,U(d.left-2));x1=std::max(x1,U(d.right-1));
        y0=std::min(y0,U(d.top-1));y1=std::max(y1,U(d.bottom));
    }
    const H *code=nullptr;
    ~Nano() override {
        if(rom.file)fclose(rom.file);
        if(rom.scratch)release(rom.scratch);
        for(auto block:rom.blocks)if(block)release(const_cast<B *>(block));
    }
    bool load(const char *path,void *(*alloc)(size_t),const char **error) {
        auto &f=rom.file;
        *error="CHECK NANO ROM";
        f=fopen(path,"rb");
        if(!f)return false;
        rom.scratch=static_cast<B *>(alloc(PAGE));
        if(!rom.scratch){*error="LOW MEMORY";return false;}
        bool streaming=false;
        U h=2166136261u;
        for(U i=0;i<NANO_BYTES/PAGE;i++) {
            B *buf=rom.scratch;
            if(fread(buf,1,PAGE,f)!=PAGE)return false;
            U len=std::min(PAGE,SparseRom::first-i*PAGE);
            h=hash(buf,len,h);
            if(!i && h!=NANO_BL_FP)return false;
            if(len<PAGE)memcpy(rom.nv,buf+len,sizeof rom.nv);
            U j=0;while(j<len && !buf[j])++j;
            if(j==len)continue;
            B *dst=streaming?nullptr:static_cast<B *>(alloc(PAGE));
            if(!dst) {
                if(i<3){*error="LOW MEMORY";return false;}
                streaming=rom.backed[i]=true;
            } else {
                memcpy(dst,buf,PAGE);rom.blocks[i]=dst;
            }
        }
        if(h!=BODY || fgetc(f)!=EOF || ferror(f))return false;
        if(!streaming){
            fclose(f);f=nullptr;release(rom.scratch);rom.scratch=nullptr;
        }
        code=reinterpret_cast<const H *>(rom.blocks[0]);
        *error=nullptr;
        return true;
    }
    void init() {
        cpu.reset_state();cpu.m_bus=this;cpu.m_ram=s.ram;cpu.m_ram_limit=RAM-1;
        cpu.m_win_base=~0u;cpu.m_win_mask=0;cpu.m_win_ptr=nullptr;
        cpu.accelerate=false;cpu.fault=false;
        *cpu.m_core=s.cpu;
        changed=true;keys=scans=0;x0=y0=0;x1=y1=SIDE;
    }
    void boot() {
        memset(&s,0,sizeof(s));
        // The SPI start-up routine has already set up the 2 Kiword stack.
        // Execute the cartridge's own data initializers and main routine.
        s.cpu.m_r[0]=0x7ff;s.cpu.m_r[6]=ENTRY>>16;s.cpu.m_r[7]=H(ENTRY);
        s.cpu.m_pri=8;s.cpu.m_fir_move=1;s.cpu.m_divq_bit=~0u;
        init();
    }
    H read16(U a) override {
        if(a<RAM)return s.ram[a];
        auto io=s.io;
        if(a>=0x300000)return rom.read16((a-0x300000)*2+U(io[0xe9]&3)*0x200000);
        if(a>=0x200000)return rom.read16((a-0x200000)*2);
        if(a<0x3000 || a>=0x3100)return 0;
        unsigned k=a-0x3000;
        switch(k) {
        case 0: {
            // A and C are active high, B is active low and wakes the CPU.
            U input=((keys&1)<<9)|((keys&2)<<5)|((keys&4)<<8);
            return (io[1]&io[2])|((input^0x40)&~io[2]);
        }
        case 4:return io[5]&io[6]; // not charging
        case 8:return io[9];
        case 0x15:return io[k]+=0x1000; // settle timer for the two GPIO probes
        case 0x39:return io[k]&~2u;
        case 0x70:return io[k]&0x7fff;
        case 0x71:return 0xb800; // nominal charged cell
        case 0x95:case 0xe5:return 4; // synchronous SPI, transfer complete
        case 0xe0:return io[k]&~0x800u;
        case 0xe4:return s.spi.fifo[s.spi.rd++&15];
        default:return io[k];
        }
    }
    void write16(U a,H v) override {
        if(a<RAM){s.ram[a]=v;return;}
        if(a<0x3000 || a>=0x3100)return;
        auto io=s.io;
        unsigned k=a-0x3000;
        switch(k) {
        case 9:
            if((v^io[k])&32) {
                if((v&32) && s.spi.cmd==2)s.spi.enable=0;
                s.spi.select();
            }
            break;
        case 0x33:s.phase=0;break;
        case 0x36:if(v==0x5555)s.sleeping=1;break;
        case 0x51:case 0x54:io[k]&=~v;return;
        case 0x92:
            if(io[1]&16) {
                s.display.data(B(v));
                if(s.display.cmd==0x2c && !s.dirty){mark_window();s.dirty=1;}
            } else {
                s.display.command(B(v));
                if(B(v)==0x2c && s.dirty)mark_window();
            }
            break;
        case 0xe0:if(v&0x800){s.spi.rd=s.spi.wr=0;s.spi.select();}break;
        case 0xe2:s.spi.send(rom,B(v));break;
        }
        io[k]=v;
    }
    H fetch(U pc) {
        if(pc<RAM)return s.ram[pc];
        if(pc-0x200000<0x18000) {
            auto block=reinterpret_cast<const H *>(rom.blocks[(pc-0x200000)>>15]);
            if(block)return block[pc&0x7fff];
        }
        cpu.fault=true;
        return 0;
    }
    unsigned voice() const {
        const H *io=s.io;
        if(!(io[0x16]&0x80) || !(io[0x23]&0x8000) || s.sleeping)return 0;
        U div=65536-io[0x12];
        // GPCE200A PWM emits one cycle per reload. The two short
        // cues in the capture measure ~2.97/3.15 kHz. This divider is
        // independent of the 64 Hz game timer and the 2 Hz RTC.
        return (40960000u+div/2)/div;
    }
    // Fast paths are confined to the verified code image.
    bool fast(U pc,U *r);
    bool execute(bool timers) {
        auto &core=*cpu.m_core;U *r=core.m_r;
        // Only overshoot carries across slices. No credit for idle time.
        core.m_icount=QUANTUM+std::min(core.m_icount,0);
        while(!s.sleeping && !rom.fault && !cpu.fault && core.m_icount>0) {
            U irq=s.io[0x53]&s.io[0x54]&0x205u;
            if(irq && core.m_enable_irq && !core.m_irq) {
                unsigned line=(irq&512)?6:7;
                cpu.trigger_irq(line);
                if(!core.m_irq)return false;
                // GP3X mask trampoline saves R4 and R3. Each cartridge
                // vector starts with POP R3,R4 and ends with RETI.
                cpu.push(r[4],r);cpu.push(r[3],r);
                r[6]=0x20;r[7]=code[0x12+line];
            }
            // During a host overrun finish any IRQ normally but do not
            // run the foreground dispatcher ahead of the panel.
            if(timers && !core.m_irq)return true;
            U pc=cpu.pc();
            // During the feint the CPU finishes a pose, finds a pending
            // timer and immediately draws another pose or the command list.
            // 1f4 is the pass that actually ran. 1f3 may already be the
            // next one. Hand off here, never on individual RAMWR windows.
            if(pc==0x207a8b && (!s.ram[0x277] ||
               (s.dirty && s.display.visible && s.ram[0x1f0]==0x12 && s.ram[0x1f4]==2))) {
                // The previous loop already advanced the guest RNG.
                // Park only at the completed tick, never halfway through
                // a sprite or between the two halves of a menu redraw.
                s.quiet=1;s.stall=0;
                if(s.dirty && s.display.visible){s.dirty=0;changed=true;}
                return true;
            }
            if(pc==0x2079f1){s.shutdown=s.sleeping=1;break;}
            H op=fetch(pc);
            if(cpu.fault)break;
            if(pc==0x205e00)++scans;
            if(pc==0x205e6a) {
                // GP3X has just latched a changed GPIO sample. The board
                // driver has already debounced it. Enter the ROM's normal
                // acceptance path now instead of waiting three more IRQs.
                // Keep its one-shot, chord, release and held-key logic.
                s.ram[0x1ef]=0;
                core.m_icount-=4;r[7]=0x5e28;
                continue;
            }
            if(pc==0x20489b)r[1]=1; // LCD power settling
            if(pc==0x209e5b && r[5]<RAM)s.ram[r[5]]=50000; // ADC settling
            // RAM overlays are shared with the flash programming routines.
            if(pc==0xd12 && op==0x2241 && s.ram[0xd13]==0x4e43)r[1]=1;
#ifndef NANO_REFERENCE
            if(sites.possible(pc) && fast(pc,r))continue;
            // The compositor spends most of its time moving 16-bit
            // locals. Direct RAM only, never SP/BP/SR/PC, I/O or a
            // segment crossing. Keep the same cycle debit and N/Z.
            U reg=(op>>9)&7;
            if(reg>=1 && reg<=4 && r[7]!=0xffff) {
                U mode=op&0xf1c0,offset=op&63;
                if((mode==0x9000 || mode==0xd000) && r[5]<RAM-offset) {
                    H &word=s.ram[r[5]+offset];
                    if(mode==0xd000)word=r[reg];
                    else {
                        r[reg]=word;
                        r[6]=(r[6]&~(UNSP_N|UNSP_Z)) | (word&0x8000?UNSP_N:word?0:UNSP_Z);
                    }
                    core.m_icount-=6;++r[7];continue;
                }
                if(mode==0x9040) {
                    r[reg]=offset;
                    r[6]=(r[6]&~(UNSP_N|UNSP_Z)) | (offset?0:UNSP_Z);
                    core.m_icount-=2;++r[7];continue;
                }
            }
#endif
            if(r[7]!=0xffff)++r[7];else cpu.add_lpc(1);
            int before=core.m_icount;
            cpu.execute_one(op);
            // Some extension opcodes have no timing in the shared core.
            if(core.m_icount==before)core.m_icount-=2;
        }
        s.quiet=0;
        if(s.sleeping)s.stall=0;
        else if(++s.stall>16000)return false;
        return !cpu.fault && !rom.fault;
    }
    bool step(unsigned us,unsigned buttons,uint64_t origin,DmcToneSink emit,bool timers=false) {
        keys=buttons&7;
        unsigned hz=voice();
        if(emit)emit(origin,hz);
        unsigned elapsed=0;
        bool pose=false;
        while(us) {
            unsigned step=std::min<U>(us,PWM-s.subtick);
            s.subtick+=step;elapsed+=step;us-=step;
            if(s.subtick<PWM)continue;
            s.subtick=0;
            U prev=s.phase;
            s.phase=(prev+PWM)%HALF;
            if(s.phase<prev)s.io[0x54]|=1;
            if(!timers && s.phase/PERIOD!=prev/PERIOD)s.io[0x54]|=4;
            s.io[0x54]|=512;
            if(s.sleeping && !s.shutdown && ((keys&2) || (s.io[0x53]&s.io[0x54]&1)))
                s.sleeping=0;
            if(!s.sleeping && (!s.quiet || s.ram[0x277] || (s.io[0x53]&s.io[0x54]&0x205))) {
                // Keep the completed jump stable through the other half of
                // this worker slice. IRQs and the buzzer still run. The next
                // call consumes the pending tick without waiting for a new one.
                if(!execute(timers || pose))return false;
                if(s.quiet && changed && s.ram[0x277] && us<PWM*2)pose=true;
                if(emit && voice()!=hz) {hz=voice();emit(origin+elapsed*1000ULL,hz);}
            }
        }
        return true;
    }
};
#include "nano_fast.inc"

Nano *nano_open(const char *path,const char **error,void *(*allocate)(size_t),void (*release)(void *)) {
    *error="LOW MEMORY";
    void *p=allocate(sizeof(Nano));if(!p)return nullptr;
    auto n=new(p) Nano{};
    n->allocate=allocate;n->release=release;
    if(!n->load(path,allocate,error)){nano_close(n);return nullptr;}
    n->boot();return n;
}
void nano_close(Nano *n) {
    if(n){auto release=n->release;n->~Nano();release(n);}
}
void nano_reset(Nano *n){n->boot();}
U nano_scans(const Nano *n){return n->scans;}
bool nano_training(const Nano *n){
    U mode=n->s.ram[0x1f0];
    return mode>=0x11 && mode<=0x13;
}
unsigned nano_lift_cue(const Nano *n) {
    const H *p=n->s.ram;
    if(p[0x1f0]!=0x13)return 0;
    // The cartridge reads A at 20cbad and increments 0256 even when
    // the glyph is hidden. Resolve the actual A layer via its slot, as
    // the 10th press can hide it before the blink counter advances.
    U slot=p[0x228];
    if(p[0x1f3]!=2 || p[0x1f4]!=2 || p[0x257]>=20 || slot>=15)
        return NANO_LIFT_CLOSED;
    const H *a=p+0x33b+22*slot;
    if(a[19]!=3 || a[1]!=0x38c7 || a[2]!=0x41)return NANO_LIFT_CLOSED;
    return 2+p[0x257]/2;
}
NanoBall nano_ball(const Nano *n) {
    const H *p=n->s.ram;
    if(p[0x1f0]!=0x11 || p[0x1f4]!=2 || p[0x274]!=1 || p[0x259]>=8 ||
       !p[0x257] || p[0x257]>255 || p[0x225]>=15)return {};
    const H *a=p+0x33b+22*p[0x225];
    // Ignore the clipped endpoints even in FULL (four pixels per edge).
    if(a[19]!=3 || a[3]<4 || a[5]<4 || U(a[3])+a[7]>124 || U(a[5])+a[9]>124)return {};
    return {B(p[0x259]),B(p[0x257]),B(n->code[0x1d5a+p[0x259]])};
}
bool nano_asleep(const Nano *n){return n->s.sleeping!=0;}
bool nano_powered_off(const Nano *n){return n->s.shutdown!=0;}
U nano_pwm_us(const Nano *n) {
    // IRQ6 at 207c9d: a divider reaches its limit, then the gate
    // counter counts down THROUGH zero. Never predict the next tone.
    const auto &s=n->s;
    const H *p=s.ram;
    if(!(s.io[0x53]&512) || !p[0x283] || p[0x2b7]==0xffff || !n->voice())return 0;
    U end=(1u+p[0x2b7])*p[0x2b6];
    if(end<=p[0x2b5])return 0;
    // Bound extrapolation if the worker is stopped during a long gate.
    return std::min<U>(256,end-p[0x2b5])*PWM-s.subtick;
}
U nano_sleep_us(const Nano *n) {
    const State &s=n->s;
    // Only the copied standby loop may defer time. It handles the 2 Hz
    // ticks locally through second 59, then returns to the game dispatcher.
    if(!s.sleeping || s.shutdown || n->cpu.pc()!=0xc7c || s.io[0x53]!=1 ||
       s.ram[0x1f5]>=60 || s.ram[0x1f8]>=2)return 0;
    U halves=(60u-s.ram[0x1f5])*2-s.ram[0x1f8];
    return halves*HALF-s.phase-s.subtick;
}
bool nano_ready(const Nano *n){return n->changed && n->s.quiet && !n->s.sleeping;}
const H *nano_pixels(const Nano *n){return n->s.display.pixels;}
bool nano_bounds(const Nano *n,B *left,B *right) {
    if(n->x0>=n->x1 || n->y0>=n->y1 ||
       (!n->x0 && !n->y0 && n->x1==SIDE && n->y1==SIDE))return false;
    memset(left,n->x0,SIDE);
    memset(right,0,SIDE);
    memset(right+n->y0,n->x1,n->y1-n->y0);
    return true;
}
void nano_posted(Nano *n){n->changed=false;n->x0=n->y0=SIDE;n->x1=n->y1=0;}
U nano_pc(const Nano *n){return n->cpu.pc();}
bool nano_step(Nano *n,U us,unsigned keys,uint64_t origin,DmcToneSink emit){
    return n->step(us,keys,origin,emit);
}

bool nano_wait(Nano *n,U us,uint64_t origin,DmcToneSink emit) {
    return n->step(us,n->keys,origin,emit,true);
}

bool nano_save(Nano *n,const char *path) {
    if(n->rom.fault || n->cpu.fault)return false;
    State &s=n->s;
    s.cpu=*n->cpu.m_core;
    Header h={MAGIC,1,BODY,sizeof(s)+sizeof n->rom.nv,
              hash(n->rom.nv,sizeof n->rom.nv,hash(&s,sizeof s))};
    FILE *f=fopen(path,"wb");if(!f)return false;
    bool ok=fwrite(&h,1,sizeof h,f)==sizeof h && fwrite(&s,1,sizeof s,f)==sizeof s &&
            fwrite(n->rom.nv,1,sizeof n->rom.nv,f)==sizeof n->rom.nv;
    return !fclose(f) && ok;
}
bool nano_load(Nano *n,const char *path) {
    FILE *f=fopen(path,"rb");if(!f)return false;
    // Stage the complete save. A torn or incompatible file must never
    // replace either the current machine or its writable flash sectors.
    struct Snapshot {State state; B nv[sizeof n->rom.nv];};
    static_assert(sizeof(Snapshot)<=PAGE);
    auto mem=n->rom.scratch?n->rom.scratch:n->allocate(sizeof(Snapshot));
    if(!mem){fclose(f);return false;}
    if(n->rom.scratch)memset(n->rom.cache_tag,0,sizeof n->rom.cache_tag);
    auto snap=new(mem) Snapshot;
    Header h{};
    State &s=snap->state;
    bool ok=fread(&h,1,sizeof h,f)==sizeof h && h.magic==MAGIC && h.version==1 &&
        h.body==BODY && h.bytes==sizeof(s)+sizeof snap->nv &&
        fread(&s,1,sizeof s,f)==sizeof s &&
        fread(snap->nv,1,sizeof snap->nv,f)==sizeof snap->nv && fgetc(f)==EOF &&
        !ferror(f) && h.digest==hash(snap->nv,sizeof snap->nv,hash(&s,sizeof s)) &&
        s.subtick<PWM && s.phase<HALF && s.phase%PWM==0 && s.cpu.m_r[0]<RAM &&
        s.cpu.m_r[7]<=65535 && s.cpu.m_divq_bit+1u<=32 && s.cpu.m_sb<16 &&
        s.cpu.m_icount>=-32768 && s.stall<=16000 && s.shutdown<=1 && s.sleeping<=1 && s.quiet<=1 && s.dirty<=1;
    if(fclose(f))ok=false;
    if(ok) {
        n->s=s;
        memcpy(n->rom.nv,snap->nv,sizeof snap->nv);
        n->init();
    }
    snap->~Snapshot();
    if(!n->rom.scratch)n->release(mem);
    return ok;
}
