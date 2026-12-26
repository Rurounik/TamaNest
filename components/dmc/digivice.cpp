// Digivice Color Evolution. SPI boot, display and guest peripherals are
// independent from the GPCE4 mask ROM used by the DMC/PenC component.
#include "digivice.h"
#include "digivice_smooth.h"
#include "digi_contact.h"
#include "unsp.h"
#include <algorithm>
#include <cstdlib>
#include <cstddef>
#include <cstring>
#include <new>
#include <cmath>
#ifdef ESP_PLATFORM
#include "esp_heap_caps.h"
#include "esp_timer.h"
#endif

namespace {
using U = uint32_t;
using H = uint16_t;
using B = uint8_t;
constexpr U BOOT=0x9000, PINNED=0x120000, PAGE=8192, SLOTS=64;
constexpr U BLOCK=4096, MAX_DIRTY=32;
constexpr U RAM=0x2800, IO=0x7000, IO_END=0x8000;
constexpr U D3=0xa200e800, ARK=0x57a3df88, WHITE=0x927c6fbd;
constexpr U MAGIC=0x31535644;
void *memory(size_t n, bool fast=false) {
#ifdef ESP_PLATFORM
    if(fast) {
        void *p=heap_caps_malloc(n,MALLOC_CAP_8BIT|MALLOC_CAP_INTERNAL);
        if(p) return p;
    }
    return heap_caps_malloc(n,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
#else
    (void)fast;
    return std::malloc(n);
#endif
}
U fnv(const void *src, size_t n, U h=2166136261u) {
    const B *p=static_cast<const B *>(src);
    while(n--) h=(h^*p++)*16777619u;
    return h;
}
struct Profile {
    U delay, poll, scan, divide;
    U shift64, mul64, div64;
    unsigned buttons;
    H contact, session; // RAM word addresses for these program revisions
};
// Wait instructions in these particular program revisions. The CPU still
// executes the game's frame, input, RTC and scene code.
constexpr Profile profiles[]={
    {},
    {0x44c1c,0x4adbe,0x5631b,0x57a92,0x5794f,0x57629,0x574d5,5,0x12bb,0x14e9},
    {0x49011,0x50676,0x5f815,0x60ff4,0x60eb1,0x60b8b,0x60a37,6,0x12c6,0x14d8},
    {0x430aa,0x4a0ee,0x5187d,0x52f26,0xffb4,0x52b12,0x529be,4,0x150b,0x1725}
};
#include "digivice_transform.inc"
struct Voice {
    U addr,words,rate,phase,volume,part;
    int value,prev,index;
    H data,packed;
};
struct Registers {
    Voice voices[16];
    unsp_device::internal_unsp_state cpu;
    H regs[IO_END-IO], rtc[256], palette2[256];
    U address, status, config, rx, panel, ref, fraction, sectors;
    U scan, irq, sampled;
    U index[MAX_DIRTY];
};
struct Header { U magic, model, edition, id, size, count, sum; };

}

DvModel dv_model(U fp) {
    return fp==D3?DV_D3:fp==ARK?DV_ARK:fp==WHITE?DV_25:DV_UNKNOWN;
}
U dv_edition(FILE *f,DvModel m) {
    if(!f || (m!=DV_D3 && m!=DV_ARK)) return 0;
    U v=0;
    if(fseek(f,m==DV_D3?0x140074:0x172074,SEEK_SET) || fread(&v,4,1,f)!=1) return ~0u;
    return v;
}
const char *dv_title(DvModel m,U v) {
    if(m==DV_D3) return v==0?"D-3 DAISUKE":v==0x19484f3d?"D-3 KEN":v==0xc47e2839?"D-3 PAILDRAMON":"D-3 COLOR";
    if(m==DV_ARK) return v==0x7fb42512?"D-ARK BLUE":v==0x25139b43?"D-ARK RED":"D-ARK COLOR";
    return m==DV_25?"DIGIVICE 25TH":"DIGIVICE";
}
H dv_pins(DvModel m,unsigned k) {
    // GPIO C is active low. The D-Ark reader is the sixth key, PC11.
    static constexpr H masks[4][6]={
        {}, {0x80,0x100,0x40,0x10,0x20,0},
        {0x20,0x10,0x40,0x80,0x100,0x800},
        {0x100,0x40,0,0x80,0x20,0}
    };
    H pins=0;
    if(unsigned(m)<4) for(unsigned i=0;i<6;i++) if(k&(1u<<i)) pins|=masks[m][i];
    return pins;
}

struct Digivice final : UnspBus {
    unsp_20_device cpu;
    FILE *file=nullptr;
    DvModel model=DV_UNKNOWN;
    Profile hw{};
    U order_loop=0;
    U id=0,edition=0,age=0,pc=0;
    H *ram=nullptr,*pixels=nullptr;
    B *boot=nullptr,*dirty=nullptr;
    #include "digivice_pages.inc"
    Registers *state=nullptr;
    unsigned pending=0,held=0,sample=0,scan=0;
    // D-Ark reads six pins separately, once per guest frame. Queue edges
    // in order instead of OR-ing fast taps into a single chord.
    B press[8]={};
    unsigned push=0,pop=0;
    void scan_keys() {
        if(model!=DV_ARK || push==pop) {sample=held|pending;pending=0;return;}
        unsigned edge=press[pop%8];
        if(edge&sample) {sample=0;return;} // release between repeated taps
        sample=edge;++pop;
    }
    const int16_t (*motion)[3]=nullptr;
    int16_t live[DV_FIFO][3];
    unsigned motion_byte=0;
    U last_render_us=0;
    bool awaiting_palette=false,frame=false, wait=false, irq=false, off=false, io_error=false;
    ~Digivice() override {
        if(file) fclose(file);
        free(staging);free(transform);
        for(auto *chunk:chunks)free(chunk);
        free(boot); free(ram); free(pixels); free(directory); free(state); free(dirty); free(canvas);free(memo);free(tiles);
    }
    H reg(U a) const { return state->regs[a-IO]; }
    H &reg(U a) { return state->regs[a-IO]; }
    const B *rom(U address) {
        U a=address&(DV_BYTES-1);
        if(a<PINNED) return boot+a;
        for(unsigned i=0;i<state->sectors;i++)
            if(state->index[i]==a/BLOCK) return dirty+i*BLOCK+a%BLOCK;
        return page(a);
    }
    B *sector(U address) {
        repaint=true;
        U a=address&(DV_BYTES-1), n=state->sectors;
        if(a<PINNED) { io_error=true;return nullptr; }
        for(unsigned i=0;i<n;i++) if(state->index[i]==a/BLOCK) return dirty+i*BLOCK;
        if(n>=MAX_DIRTY) { io_error=true; return nullptr; }
        B *out=dirty+n*BLOCK;
        memcpy(out,page(a&~(BLOCK-1)),BLOCK);
        state->index[n]=a/BLOCK;state->sectors++;
        return out;
    }
    H word(U a) {
        H v;
        memcpy(&v,rom((a-BOOT)*2),2);
        return v;
    }
    H read16(U a) override {
        if(a<RAM) return ram[a];
        if(a>=BOOT) {
            if(a>=0x200000 && a<0x400000 && (reg(0x7810)&7))
                a=(a&0x1fffff)|(U(reg(0x7810)&7)<<21);
            return word(a);
        }
        if(a<IO || a>=IO_END) return 0;
        if(a>=0x7300 && a<0x7400 && (reg(0x703a)&8)) return state->palette2[a-0x7300];
        H v=reg(a);
        switch(a) {
        case 0x705c: { constexpr H id_lcd[]={0,0x83,0x76,0xf};return id_lcd[state->panel++&3]; }
        case 0x7072:
            // The ROM uploads object addresses first, writes the palettes,
            // then polls the transfer. Publish only the completed pair.
            if(awaiting_palette) {frame=true;awaiting_palette=false;}
            return v;
        case 0x780f: return 2;
        case 0x7819: return 0;
        case 0x7860: return (reg(0x7861)&0xfffe)|(state->ref++&1);
        case 0x7870: {
            H levels=reg(0x7871);
            if(pc==hw.scan) {
                if(!scan)scan_keys();
                scan=(scan+1)%hw.buttons;
                levels&=~dv_pins(model,sample);
            }
            return levels;
        }
        case 0x7876:return reg(0x7871);
        case 0x7880:return reg(0x7881);
        case 0x78c0:return v|0x10;
        case 0x78c1:return v&~0x20;
        case 0x78c3: {
            // The game reads 25 six-byte XYZ tuples on a FIFO interrupt.
            // QMI8658 +/-4 g to the guest's +/-2 g, left aligned.
            if(!motion || motion_byte>=DV_FIFO*6) return 0;
            unsigned pos=motion_byte++;
            int value=motion[pos/6][(pos/2)%3]*2;
            H raw=H(std::clamp(value,-32768,32767))&0xfff0;
            return (raw>>((pos&1)*8))&255;
        }
        case 0x79a1:return (v&~0x70)|0x8000;
        case 0x79a2:return 22000; // battery input, nominal 4 V
        case 0x79f4:return 1;
        case 0x79f5:return state->rtc[reg(0x79f1)&255];
        case 0x7a1c:return reg(a)+=0x6000;
        case 0x7af0:return __builtin_bswap16(v);
        case 0x7b40:return (v&0xfff)|0x8001|(state->rx>=(reg(0x7b48)+1u)/2?0x4000:0);
        case 0x7b46:
            switch(reg(0x7b41)) {
            case 0x9f:return state->rx==1?0x20c2:0x19;
            case 5:return state->status;
            case 0x15:return state->config;
            default:return 0;
            }
        default:return v;
        }
    }
    void dma(U a,H control) {
        const H *r=&reg(a);
        const U src=r[1]|(U(r[4])<<16),dst=r[2]|(U(r[5])<<16),size=r[3]|(U(r[6])<<16);
        if(size>0x10000 || dst>=IO_END || (!(control&16)&&size>IO_END-dst)) {io_error=true;return;}
        const bool fixed=control&0x80;
        if(dst<RAM && size<=RAM-dst && !(control&16) && fixed) {
            std::fill_n(ram+dst,size,read16(src));
        } else if(!fixed && !(control&16) && src<RAM && size<=RAM-src &&
                  dst==0x7300 && size<=256) {
            H *palette=(reg(0x703a)&8)?state->palette2:&reg(0x7300);
            memcpy(palette,ram+src,size*sizeof(H));
        } else {
            for(U i=0;i<size;i++) {
                U target=dst+((control&16)?0:i);
                if(target>=0x7a80 && target<0x7ab0) {io_error=true;return;}
                write16(target,read16(src+(fixed?0:i)));
            }
        }
        reg(0x7abf)|=1u<<((a-0x7a80)/8);
    }
    #include "digivice_dac.inc"
    #include "digivice_audio.inc"
    void write16(U a,H v) override {
        if(a<RAM) {ram[a]=v;return;}
        if(a<IO || a>=IO_END) return;
        if(a>=0x7300 && a<0x7400 && (reg(0x703a)&8)) { state->palette2[a-0x7300]=v;return; }
        if(a==0x7abf || a==0x7063 || (a>=0x78ab && a<=0x78ae) || (a>=0x78a0&&a<=0x78a3)) {reg(a)&=~v;return;}
        if(a>=0x7a80 && a<0x7ab0 && !(a&7) && (v&1)) {dma(a,v);v&=~1;}
        switch(a) {
        case 0x7072: {
            U dst=reg(0x7071)+512u*(reg(0x707e)&1);
            if(dst<0x7400 || dst+v>=0x7800) {io_error=true;return;}
            const U src=reg(0x7070);
            if(src<RAM && v<RAM-src)memcpy(&reg(dst),ram+src,(v+1u)*sizeof(H));
            else for(U i=0;i<=v;i++)reg(dst+i)=read16(src+i);
            if(!(reg(0x707e)&1)) awaiting_palette=true;
            v=0;
            break;
        }

        case 0x78f0:case 0x78f8: {
            unsigned i=(a-0x78f0)/8;
            reg(0x78a0)&=~(16u<<i);
            if((reg(a)^v)&0x4000)dac[i].reset();
            break;
        }
        case 0x780d:
            // Park at HALT. On normal resume, latch the enabled wake pins.
            if(v==0x500a) {reg(0x78ac)|=reg(0x7877);off=true;}
            break;
        case 0x780c: if(v==0x5005 && reg(0x7062)) irq=true;break;
        case 0x79f3: if(v==1) state->rtc[reg(0x79f1)&255]=reg(0x79f2);break;
        case 0x7b41:
            state->rx=0;
            state->address=reg(0x7b43)|(U(reg(0x7b44))<<16);
            if(v==0x2b7) state->config|=0x20;
            if((v&255)==6) state->status|=2;
            else if((v&255)!=5) state->status&=~2u;
            if(v==0x21) if(B *p=sector(state->address)) memset(p,255,BLOCK);
            break;
        case 0x7b45:
            if(reg(0x7b41)==0x12) {
                U addr=state->address++;
                if(B *p=sector(addr)) p[addr%BLOCK]=v;
            }
            break;
        case 0x7b46:state->rx++;break;
        case 0x7b8b:key_on(v);break;
        case 0x7b80:reg(0x7b8f)&=v;break;
        case 0x7b8f:return;
        }
        reg(a)=v;
    }
    #include "digivice_video.inc"
    void init() {
        repaint=true;
        has_picture=false;
        memo_init();
        if(!reg(0x7810))reg(0x7810)=1;
        audio_sp=audio_flags=0;
        for(auto &stream:dac)stream.reset();
        cpu.reset_state();
        cpu.fault=false; cpu.accelerate=false;
        cpu.m_win_base=~0u;cpu.m_win_ptr=nullptr;cpu.m_win_mask=0;
        cpu.m_vectorbase=0xfff0;cpu.m_bus=this;cpu.m_ram=ram;cpu.m_ram_limit=RAM-1;
        pending=held=sample=scan=0;push=pop=0;
        motion=nullptr;motion_byte=0;
        awaiting_palette=frame=wait=irq=off=io_error=false;
        auto &s=*cpu.m_core;
        s.m_fir_move=1;s.m_pri=8;s.m_divq_bit=~0u;
        s.m_r[7]=word(BOOT+0x3e);
    }
    void reset() {
        U n=state->sectors;
        memset(state,0,offsetof(Registers,index));state->sectors=n;
        memset(ram,0,RAM*2);memset(pixels,0,DV_SIDE*DV_SIDE*2);
        state->status=0x40;state->config=0x80;state->rtc[1]=1;
        init();
    }
    #include "digivice_cache.inc"
    #include "digivice_draw.inc"
    #include "digivice_cpu.inc"
    int run(unsigned us,unsigned keys,unsigned budget,DvTween *out=nullptr) {
        auto &s=*cpu.m_core;
        clock_dac(us);
        const unsigned edge=keys&~held;
        if(model==DV_ARK) {
            if(edge && push-pop<8) {press[push%8]=B(edge);++push;}
        } else pending|=edge;
        held=keys;
        // Reload D120 at 48 MHz. Advance the timer in bulk, including wrap.
        if(reg(0x7a00)&0x2000) {
            U delta=std::min(us,250000u)+state->fraction;
            ram[0]+=delta/250;
            state->fraction=delta%250;
        }
        wait=false;
        const H *code=reinterpret_cast<const H *>(boot);
        while(budget && !frame && !cpu.fault && !io_error && !off) {
            if(audio_sp)restore_audio_context();
            if((dac[0].request||dac[1].request) && s.m_enable_irq && !s.m_irq)refill();
            if(irq && !audio_sp && s.m_enable_irq && !s.m_irq) {
                irq=false;reg(0x7063)|=1;cpu.trigger_irq(5);
            }
#ifndef DV_REFERENCE
            if(!(irq && !s.m_irq)) {
                if(cpu.pc()==0xc8c) {
                    unsigned used=led_pairs(budget);
                    if(used) {budget-=used;continue;}
                }
                budget=local_run(budget);
                if(audio_sp)restore_audio_context();
                if(!budget)break;
            }
#endif
            --budget;
            pc=cpu.pc();
            H op;
            if(pc-BOOT<PINNED/2) op=code[pc-BOOT];
            else if(pc<RAM) op=ram[pc];
            else if(pc>=BOOT) op=word(pc);
            else {cpu.fault=true;break;}
            // Collapse hardware settling loops. Never skip the game's own
            // delay routine: return control to the host until its tick is due.
            if(pc==hw.poll && op==0x98e4) {
                U bp=s.m_r[5];
                if(bp+5<RAM && H(ram[0]-ram[bp])<ram[bp+5]) {wait=true;break;}
            } else if(pc==hw.delay && op==0x9801 && s.m_r[5]+1<RAM) {
                ram[s.m_r[5]+1]=code[pc-BOOT+2]+1;
            } else if(pc==0 && ram[8]==0x2241) {
                s.m_r[1]=1;
            } else if(op==0x9803 && pc-BOOT<PINNED/2-12 && code[pc-BOOT+1]==0xd806
                      && code[pc-BOOT+11]==0x423f && s.m_r[5]+4<RAM) {
                ram[s.m_r[5]+3]=0x4240;ram[s.m_r[5]+4]=15;
            } else if(op==0xee41 && !s.m_enable_irq && (reg(0x7889)&0x2000)) {
                return DV_ERROR; // shutdown loop, never replace a resumable save
            }
            if(op==0xf145 && decode_packet(pc,code))continue;
            cpu.add_lpc(1);
            s.m_icount=100;cpu.execute_one(op);
        }
        if(cpu.fault || io_error) return DV_ERROR;
        if(off) {off=false;motion=nullptr;return DV_OFF;}
        if(frame) {
            frame=false;motion=nullptr;
#ifdef ESP_PLATFORM
            const int64_t started=esp_timer_get_time();
#endif
            render(out);
#ifdef ESP_PLATFORM
            last_render_us=U(esp_timer_get_time()-started);
#endif
            return io_error?DV_ERROR:DV_FRAME;
        }
        return wait?DV_WAIT:DV_MORE;
    }
    U checksum() const {
        U h=fnv(state,sizeof(*state));
        h=fnv(ram,RAM*2,h);
        return fnv(dirty,state->sectors*BLOCK,h);
    }
    bool save(const char *path) {
        if(io_error || cpu.fault) return false;
        state->cpu=*cpu.m_core;
        state->scan=scan;state->sampled=sample;
        // Bit 0 retains its old meaning. Additional flags fit above it.
        state->irq=unsigned(irq)|(unsigned(awaiting_palette)<<1)|(audio_sp<<2)|(audio_flags<<16);
        Header h={MAGIC,U(model),edition,id,sizeof(Registers),state->sectors,checksum()};
        FILE *f=fopen(path,"wb");
        if(!f) return false;
        bool ok=fwrite(&h,sizeof(h),1,f)==1 && fwrite(state,sizeof(*state),1,f)==1 &&
                fwrite(ram,2,RAM,f)==RAM && fwrite(dirty,BLOCK,h.count,f)==h.count;
        if(fclose(f)!=0) ok=false;
        return ok;
    }
    bool load(const char *path) {
        FILE *f=fopen(path,"rb");
        if(!f) return false;
        Header h{};
        bool ok=fread(&h,sizeof(h),1,f)==1 && h.magic==MAGIC && h.model==unsigned(model) &&
                h.id==id && h.edition==edition && h.size==sizeof(*state) && h.count<=MAX_DIRTY &&
                fread(state,sizeof(*state),1,f)==1 && state->sectors==h.count &&
                fread(ram,2,RAM,f)==RAM && fread(dirty,BLOCK,h.count,f)==h.count &&
                fgetc(f)==EOF && !ferror(f) && checksum()==h.sum;
        fclose(f);
        if(ok) {
            for(U i=0;i<h.count;i++)
                if(state->index[i]>=DV_BYTES/BLOCK || state->index[i]<PINNED/BLOCK) return false;
            bool legacy=!reg(0x7810);
            init();*cpu.m_core=state->cpu;
            if(legacy)restore_legacy_streams();
            scan=state->scan%hw.buttons;irq=state->irq&1;awaiting_palette=state->irq&2;
            audio_sp=(state->irq>>2)&0x3fff;audio_flags=state->irq>>16;sample=state->sampled;
            render();
        }
        return ok && !io_error;
    }
};
Digivice *dv_open(const char *path,U fp,const char **why) {
    *why="LOW MEMORY";
    void *p=memory(sizeof(Digivice),true);
    if(!p) return nullptr;
    Digivice *d=new(p) Digivice;
    d->ram=static_cast<H *>(memory(RAM*2,true));
    d->state=static_cast<Registers *>(memory(sizeof(Registers)));
    d->dirty=static_cast<B *>(memory(MAX_DIRTY*BLOCK));
    d->boot=static_cast<B *>(memory(PINNED));
    d->pixels=static_cast<H *>(memory(DV_SIDE*DV_SIDE*2));
    d->directory=static_cast<Digivice::Directory *>(memory(sizeof(Digivice::Directory)));
    while(d->capacity<SLOTS && d->grow_cache()){}
    d->canvas=static_cast<Digivice::Canvas *>(memory(sizeof(Digivice::Canvas)));
    if(!d->canvas || !d->ram || !d->state || !d->dirty || !d->boot || !d->pixels || !d->directory || d->capacity<SLOTS) {
        dv_close(d);return nullptr;
    }
    memset(d->state,0,sizeof(Registers));
    memset(d->directory,0,sizeof *d->directory);
    *why="CHECK 32 MB ROM";
    d->model=dv_model(fp);
#ifdef ESP_PLATFORM
    // Keep headroom for the stream decoder, display and wireless services.
    if(heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)>96*1024)
        d->staging=static_cast<B *>(heap_caps_malloc(PAGE,MALLOC_CAP_DMA|MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT));
#endif
    FILE *f=d->file=fopen(path,"rb");
    if(!d->model || !f || fseek(f,0,SEEK_END) || ftell(f)!=DV_BYTES ||
       fseek(f,0,SEEK_SET) || !d->read_file(d->boot,PINNED) || fnv(d->boot,65536)!=fp) {
        dv_close(d);return nullptr;
    }
    d->id=fnv(d->boot,PINNED);d->edition=dv_edition(f,d->model);
    if(d->edition==~0u) {dv_close(d);return nullptr;}
    d->hw=profiles[d->model];
    // Only use the fused arithmetic loop when both library copies match
    // the verified 27-word routine. Modified cartridges use normal decode.
    for(U addr:{d->hw.divide,d->hw.divide-41}) {
        if(fnv(d->boot+2*(addr-BOOT),54)!=0x0ce7acfeu) d->hw.divide=0;
    }
    // Match the complete helpers, including the target of the loop.
    auto match=[&](U ip,U words,U fingerprint) {
        return ip>=BOOT && ip-BOOT<=PINNED/2-words &&
               fnv(d->boot+2*(ip-BOOT),2*words)==fingerprint;
    };
    d->draw.setup(d->model,match);
    static constexpr U codec[][3]={{},{0x578d5,0x57912,0x6e5dfac3},
        {0x60e37,0x60e74,0x559d5199},{0x52db1,0x52d74,0xef08e343}};
    const auto &c=codec[d->model];
    if(match(std::min(c[0],c[1]),122,c[2]) && match(0xad95,0xba92-0xad95,0x9775f782)) {
        bool fast=true;
#ifdef ESP_PLATFORM
        // The audio task, Wi-Fi and DMA still need internal memory.
        fast=heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)>64*1024;
#endif
        if(void *tmp=memory(sizeof(StreamTransform),fast)) {
            d->transform=new(tmp) StreamTransform;
            d->decoder[0]=c[0];d->decoder[1]=c[1];
        }
    }
    if(!match(d->hw.shift64,58,0xd1a5c843))d->hw.shift64=0;
    if(!match(d->hw.mul64,77,0x24fdb1b3))d->hw.mul64=0;
    static constexpr U halves[][2]={{},{0x81a0b042,0x935d897d},
        {0x84645ca9,0x0d40064d},{0xbf00784a,0x5233d523}};
    if(!match(d->hw.div64,79,halves[d->model][0]) ||
       !match(d->hw.div64-0x17e,79,halves[d->model][1]))d->hw.div64=0;
    // Different jump destinations in the three object ordering loops.
    static constexpr U order[][2]={{},{0x56b68,0x42af65ab},
        {0x601e7,0xdd44bab9},{0x51ebc,0xbf68aee8}};
    const auto &loop=order[d->model];
    if(match(loop[0],149,loop[1]))d->order_loop=loop[0];
    d->draw.select_bp(d->order_loop,d->hw.div64);
    // Verify all four 64x64 quadrants as a unit. At this point every page
    // slot is still empty. An unknown graphic is always displayed intact.
    if(d->model==DV_ARK || d->model==DV_25) {
        U address=d->model==DV_ARK?0x657c70:0x2401b0;
        U expected=d->model==DV_ARK?0x153b848d:0xbff8ea4d;
        // Use the same bounded SD staging buffer as normal ROM reads.
        // A failed optional mask probe must not poison the first page read.
        if(!fseek(f,address,SEEK_SET) && d->read_file(d->chunks[0],8192) &&
           fnv(d->chunks[0],8192)==expected)d->mask_base=address;
        clearerr(f);
    }
    // Optional, private to the open cartridge. Allocation failure only disables reuse.
    d->memo=static_cast<Digivice::Memo *>(memory(sizeof(Digivice::Memo)));
#ifdef ESP_PLATFORM
    if(heap_caps_get_free_size(MALLOC_CAP_SPIRAM)>=sizeof(Digivice::Tile)+1024*1024)
#endif
        d->tiles=static_cast<Digivice::Tile *>(memory(sizeof(Digivice::Tile)));
    if(d->tiles)memset(d->tiles->keys,0,sizeof d->tiles->keys);
    // Further pages are reserved only when the active working set needs them.
    d->reset();*why=nullptr;
    return d;
}
void dv_close(Digivice *d) { if(d) {d->~Digivice();free(d);} }
bool dv_save(Digivice *d,const char *path) { return d->save(path); }
bool dv_load(Digivice *d,const char *path) { return d->load(path); }
int dv_run(Digivice *d,unsigned us,unsigned k,unsigned budget) { return d->run(us,k,budget); }
int dv_run_video(Digivice *d,unsigned us,unsigned k,unsigned budget,DvTween *out) {
    return d->run(us,k,budget,out);
}
bool dv_motion_live(Digivice *d,const int16_t xyz[DV_FIFO][3]) {
    // IRQ2 at vector FFFA handles the external FIFO edge while awake.
    // VBlank (IRQ5) examines different bits. Leave the pending flag,
    // mode selection, filtering and step credit entirely to the firmware.
    const H mask=d->model==DV_25?1:2;
    const auto &s=*d->cpu.m_core;
    if(!xyz || d->motion || d->cpu.pc()==0xa || !(d->reg(0x78a6)&mask)
            || !s.m_enable_irq || s.m_irq || s.m_pri<=2) return false;
    memcpy(d->live,xyz,sizeof d->live);
    d->motion=d->live;
    d->motion_byte=0;
    d->reg(0x78a0)|=mask;
    d->cpu.trigger_irq(2);
    return true;
}
int dv_motion(Digivice *d,const int16_t xyz[DV_FIFO][3]) {
    // Substitute the motion interrupt for the key wake. The original ROM
    // counts steps, changes scenes and decides whether to go back to HALT.
    if(!xyz || d->cpu.pc()!=0xa || d->reg(0x780d)!=0x500a) return DV_ERROR;
    d->reg(0x78ac)=0;
    d->reg(0x78a0)|=d->model==DV_25?1:2;
    d->motion=xyz;d->motion_byte=0;
    int r=d->run(0,0,500000);
    d->motion=nullptr;
    return r;
}
bool dv_has_mask(const Digivice *d) { return d && d->mask_base; }
void dv_square(Digivice *d,bool enabled) {
    if(!dv_has_mask(d) || d->square==enabled)return;
    d->square=enabled;
    d->repaint=true;
    // At launch there is no display list until restore or first VBlank.
    // A live change in the picture menu still repaints immediately.
    if(d->has_picture)d->render();
}
const DvBounds *dv_bounds(const Digivice *d) {return &d->bounds;}
const H *dv_display(const Digivice *d) { return d->pixels; }
DvStats dv_stats(const Digivice *d) {
    return {d->capacity*PAGE/1024,d->reads,d->tile_hits,d->tile_misses,d->packets[0],d->packets[1],
            d->io_ms,d->io_peak,d->staging?PAGE/1024:0,{d->stream_gap[0],d->stream_gap[1]}};
}
U dv_last_render_us(const Digivice *d) {return d->last_render_us;}
U dv_pc(const Digivice *d) {return d->pc;}
const char *dv_stop_reason(const Digivice *d) {
    if(d->io_error)return "ROM IO";
    if(d->cpu.fault)return "CPU FAULT";
    return "GUEST STOP";
}
// Keep elapsed time on the worker until each due DAC interrupt has run.
// Land one timer tick before a transfer, then deliver exactly one tick
// with the new packet. The unused time belongs to the next slice. This
// keeps the first and last sample aligned even after a long card read.
unsigned dv_slice_us(const Digivice *d,unsigned due) {
    unsigned step=std::min(due,80000u);
    for(unsigned i=0;i<2;++i) {
        if(!d->active(i))continue;
        const auto &v=d->dac[i];
        const unsigned quantum=250;
        step-=step%quantum;
        if(v.us>=20000) {
            // IRQ masked by the cartridge. Give it a chance to finish
            // the critical section, but never block a timer-based wait.
            if(due<2000)return 0;
            step=std::min(step,1000u);
            continue;
        }
        const unsigned left=20000-v.us;
        step=std::min(step,left>quantum?left-quantum:left);
    }
    return step;
}
bool dv_audio(Digivice *d,unsigned samples,void (*emit)(int16_t)) {
    d->mix(samples,emit);return d->sounding();
}

// The Color Evolution SPI programs use a timer and GPIO bit 2. Their
// contact controller shares a single TX/RX buffer. Do not mistake a boot,
// audio or pedometer timer for a link, or follow a stale scene pointer.
static DmcPins dv_contact_pins(const Digivice *d) {
    if(d->off || d->io_error) return {};
    const H state=d->ram[d->hw.contact];
    const bool tx=state==2 && (d->reg(0x7a08)&0x4000) && d->reg(0x7a0a)==0xfff0 &&
                  (d->reg(0x786a)&d->reg(0x786b)&4);
    const bool rx=(state==4 || state==5) && (d->reg(0x78a7)&0x400) && (d->reg(0x786f)&4);
    if(!tx && !rx) return {};
    const U session=d->ram[d->hw.session];
    if(d->ram[d->hw.session+1] || session<0x1800 || session+12>=RAM) return {};
    // The ROM clears the session flag before finishing its last TX.
    // Drain that turn, then ignore the still-enabled input during the OK animation.
    if(rx && d->ram[session+3]!=1) return {};
    const H kind=d->ram[session];
    B service;
    if(kind==0) service=DMC_PORT_COLOR; // VS OTHERS, DGCL
    else if(kind==3 && d->model==DV_D3) service=DMC_PORT_D3;
    else if(kind==3 && d->model==DV_ARK) service=DMC_PORT_ARK;
    else if(kind==2 && d->model==DV_25) service=DMC_PORT_25;
    else return {};
    return {service,tx,rx && state==4};
}
bool dv_contact_read(Digivice *d,B service,B *bytes) {
    const auto pins=dv_contact_pins(d);
    if(!pins.driving || pins.service!=service) return false;
    H *port=d->ram+d->hw.contact;
    // The final word is accumulated by the bit timer on the physical unit.
    // Complete the local IRQ even when a malformed turn cannot go on air.
    port[8]=digi_contact::checksum(port+1);
    d->reg(0x7a08)&=~0x4000;
    d->reg(0x7a0a)=0;
    d->reg(0x786a)&=~4;
    d->reg(0x786b)&=~4;
    d->reg(0x7869)|=4;
    d->reg(0x786f)|=4;
    d->reg(0x78a7)|=0x400;
    port[0]=4;
    return digi_contact::encode(port+1,service,bytes);
}
bool dv_contact_write(Digivice *d,B service,const B *bytes) {
    const auto pins=dv_contact_pins(d);
    H words[8];
    if(!pins.ready || pins.service!=service || !digi_contact::decode(bytes,service,words)) return false;
    H *port=d->ram+d->hw.contact;
    std::memcpy(port+1,words,sizeof words);
    port[0]=5; // RX complete. The ROM consumes the record and chooses its reply.
    return true;
}

DmcPins dv_link_pins(Digivice *d,bool attached) {
    const auto pins=dv_contact_pins(d);
    if(attached || !pins.service) return pins;
    // Never offer a saved half-turn to a new peer. An interrupted guest
    // can still complete the local write and take its own retry path.
    const H *scene=d->ram+d->ram[d->hw.session];
    if(pins.ready && !scene[1] && !scene[2]) return pins;
    if(pins.driving) {
        B discard[DMC_PACKET];
        dv_contact_read(d,pins.service,discard);
    }
    return {};
}
