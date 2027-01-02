// SPDX-License-Identifier: GPL-3.0-or-later
// Only the GPCE4 worker can enter this path. The mask ROM (already
// identified at boot) polls bit 0 and IOA at its two standby PCs.
// In particular, do not infer standby from a blank ST7735.
static bool dc_idle(Dmc *d)
{
    const auto &g=d->g;
    const auto &w=d->c.cable;
    return g.m_interrupt_ctrl==0x10 && g.m_interrupt2_ctrl==1 &&
           g.m_port_in[0]==(d->ed->pendulum?0xfffd:0xffff) &&
           !(g.m_iob_direction&8) && (g.m_port_in[1]&8) &&
           !g.m_spi_tx_armed && !d->settings_us && !w.hold && !w.seq &&
           !w.timeout && !w.incoming && !w.waiting && !dmc_pins(d).service &&
           !dmc_screen_on(d) && !dmc_voice(d) && dmc_next_minute_us(d);
}

// The only shared pages are immutable code and artwork. Never touch
// the real SD cache, contact port, display or speaker during a forecast.
static Dmc *dc_clone(Dmc *src,void *space)
{
    auto q=new(space) Dmc(*src);
    auto &c=q->c;
    q->save=nullptr;
    q->rom.file=nullptr; // reject a miss before seeking
    if(q->rom.extra){
        q->rom.extra=reinterpret_cast<uint8_t*>(q+1);
        std::memcpy(q->rom.extra,src->rom.extra,SparseRom::extra_size);
    }
    c.m_core=&c.m_local_core;
    c.m_ram=q->g.ram;
    c.m_bus=&q->g;
    c.m_lcd_fill_opaque=c.m_lcd_push_opaque=&q->g;
    c.m_win_base=0xffffffffu; c.m_win_ptr=nullptr;
    q->g.m_cpu=&c;
    q->g.set_images(q->bios,block_size,&q->rom);
    return q;
}

// Bound each candidate by a real 2 Hz edge. tick() advances the masked
// sources too. From the edge onwards execute the unmodified BIOS and the
// cartridge's own minute handler. No inferred hunger, age or time writes.
// If anything happens, the edge itself belongs to the live emulator.
static uint32_t dc_silent(Dmc *d,uint32_t limit,bool (*stop)(),DmcNapInfo *info)
{
    auto &g=d->g;
    uint32_t us=0;
    while(us<limit){
        const auto left=g.m_timers[2].next-d->deadline;
        // The two verified masks re-enter standby after every half
        // second. Once the post-minute flag has cleared, only SS,
        // half-phase and the sleep-write counter change until :00.
        // Leave the minute edge and partial handlers to the CPU. Keep
        // tick() below 2^32 cycles and retain sub-microsecond phase.
        auto t=native_clock(d);
        const uint32_t phase=t[0]*2u+t[4];
        if(!t[5] && limit-us>=505000 && phase<119 && g.now()==d->deadline){
            uint32_t count=std::min<uint32_t>(80u,std::min<uint32_t>(119-phase,(limit-us-5000)/500000));
            uint32_t delta=uint32_t(left/96)+5000+(count-1)*500000;
            g.tick(delta*96u);
            g.clear_interrupt(0);
            g.m_sleep_writes+=count;
            d->deadline+=delta*96u;
            t[0]=(phase+count)/2;
            t[4]=(phase+count)&1;
            us+=delta;
            continue;
        }
        const auto n=std::min<uint32_t>(limit-us,uint32_t(left/96));
        // No pending SPI byte, key or unmasked interrupt. This is the
        // same wait as execute_run(), with the intervening polls elided.
        if(n){
            d->deadline+=uint64_t(n)*96;
            if(d->deadline>g.now()){
                d->c.m_core->m_icount=-1;
                g.tick(uint32_t(d->deadline-g.now()));
            }
            us+=n;
        }
        if(us==limit)break;
        const auto edge=us;
        const auto writes=d->writes, pwm=g.pwm_events();
        do{
            const auto slice=std::min<uint32_t>(500u,limit-us);
            d->c.sleep_spins=true;
            const bool ok=dmc_step(d,slice,0);
            d->c.sleep_spins=false;
            DmcNapEnd reason=DMC_NAP_LIMIT;
            if(!ok)reason=DMC_NAP_STEP;
            else if(dmc_screen_on(d) || d->writes!=writes)reason=DMC_NAP_SCREEN;
            else if(dmc_voice(d) || g.pwm_events()!=pwm)reason=DMC_NAP_SOUND;
            else if((g.m_interrupt_ctrl&0x2000) || (g.m_iob_direction&8))reason=DMC_NAP_LINK;
            else if(us-edge>=32000)reason=DMC_NAP_HANDLER;
            if(reason!=DMC_NAP_LIMIT){
                if(info)info->end=reason;
                return d->save ? us+slice : edge;
            }
            us+=slice;
        }while(us<limit && !dc_idle(d));
        if(stop && stop()){
            if(info)info->end=DMC_NAP_STOP;
            return edge;
        }
        if(info && phase==119 && dc_idle(d))++info->minutes;
    }
    return us;
}

uint32_t dmc_sleep_window(Dmc *d,uint32_t limit,void *(*allocate)(size_t),bool (*stop)())
{
    return dmc_sleep_forecast(d,limit,allocate,stop,nullptr);
}
uint32_t dmc_sleep_forecast(Dmc *d,uint32_t limit,void *(*allocate)(size_t),
                            bool (*stop)(),DmcNapInfo *info)
{
    if(info)*info={DMC_NAP_BUSY,0};
    if(!dc_idle(d))return 0;
    void *space=allocate(sizeof(Dmc)+(d->rom.extra?SparseRom::extra_size:0));
    if(!space){
        if(info)info->end=DMC_NAP_MEMORY;
        return std::min<uint32_t>(limit,dmc_next_minute_us(d));
    }
    if(info)info->end=DMC_NAP_LIMIT;
    Dmc *q=dc_clone(d,space);
    uint32_t span=dc_silent(q,limit,stop,info);
    q->~Dmc();
    d->release(space);
    return span;
}
uint32_t dmc_sleep_repay(Dmc *d,uint32_t elapsed)
{
    return dc_idle(d) ? dc_silent(d,elapsed,nullptr,nullptr) : 0;
}

// A checkpoint is purely speculative. Preserve the complete CPU, timer and
// RAM prefix. The immutable suffix must still be identical on the live VM.
// The regular snapshot checksum covers both halves, including Color 20th.
// At most 23 small prefixes in PSRAM, regardless of how far the RTC is set.
static constexpr size_t dc_prefix=offsetof(Saved,nv);
static bool dc_point(Dmc *d,Dmc *q,DmcSleepPath *p,void *(*allocate)(size_t))
{
    if(p->count>=DMC_PATH_SLOTS ||
       std::memcmp(d->rom.nv,q->rom.nv,sizeof(d->rom.nv)) ||
       std::memcmp(&d->g.lcd,&q->g.lcd,sizeof(d->g.lcd)) ||
       (q->rom.extra && std::memcmp(d->rom.extra,q->rom.extra,SparseRom::extra_size)))return false;
    if(!p->work){
        p->work=allocate(d->save_size());
        if(!p->work)return false;
        if(d->rom.extra)new(p->work) Saved20{};
        else new(p->work) Saved{};
    }
    void *point=allocate(dc_prefix);
    if(!point)return false;
    q->capture(*static_cast<Saved*>(p->work));
    std::memcpy(point,p->work,dc_prefix);
    p->points[p->count++]=point;
    return true;
}
void dmc_sleep_discard(Dmc *d,DmcSleepPath *p)
{
    while(p->count)d->release(p->points[--p->count]);
    if(p->work)d->release(p->work);
    p->work=nullptr;
    p->span=0;
}
uint64_t dmc_sleep_predict(Dmc *d,DmcSleepPath *p,uint64_t limit,
                           void *(*allocate)(size_t),bool (*stop)(),DmcNapInfo *info)
{
    dmc_sleep_discard(d,p);
    p->used=0;
    *info={DMC_NAP_BUSY,0};
    if(!dc_idle(d) || !limit)return 0;
    limit=std::min<uint64_t>(limit,uint64_t(DMC_PATH_STEP)*(DMC_PATH_SLOTS+1));
    void *mem=allocate(sizeof(Dmc)+(d->rom.extra?SparseRom::extra_size:0));
    if(!mem){
        info->end=DMC_NAP_MEMORY;
        return p->span=std::min<uint64_t>(limit,dmc_next_minute_us(d));
    }
    Dmc *q=dc_clone(d,mem);
    info->end=DMC_NAP_LIMIT;
    while(p->span<limit){
        const uint32_t chunk=uint32_t(std::min<uint64_t>(limit-p->span,DMC_PATH_STEP));
        const uint32_t part=dc_silent(q,chunk,stop,info);
        p->span+=part;
        // The clone can already be inside the first active instruction.
        // Never record that state, even if the activity was at the boundary.
        if(part!=chunk || info->end!=DMC_NAP_LIMIT || p->span==limit)break;
        if(!dc_idle(q)){info->end=DMC_NAP_HANDLER;break;}
        if(!dc_point(d,q,p,allocate)){info->end=DMC_NAP_MEMORY;break;}
    }
    q->~Dmc();
    d->release(mem);
    return p->span;
}
uint64_t dmc_sleep_resume(Dmc *d,DmcSleepPath *p,uint64_t elapsed)
{
    // Only the UI timer / key determines elapsed. Never restore the future.
    const uint64_t due=std::min(elapsed,p->span);
    unsigned i=unsigned(std::min<uint64_t>(due/DMC_PATH_STEP,p->count));
    uint64_t paid=0;
    if(i && dc_idle(d)){
        auto &s=*static_cast<Saved*>(p->work);
        d->capture(s);
        std::memcpy(p->work,p->points[i-1],dc_prefix);
        if(d->restore(s)){
            p->used=i;
            paid=uint64_t(i)*DMC_PATH_STEP;
        }
    }
    // On a failed restore, re-execute from the real, unchanged guest.
    // An unverified tail stays in the foreground frame/audio FIFO.
    while(paid<due && dc_idle(d)){
        const auto n=uint32_t(std::min<uint64_t>(due-paid,DMC_PATH_STEP));
        const uint32_t step=dmc_sleep_repay(d,n);
        paid+=step;
        if(step!=n)break;
    }
    dmc_sleep_discard(d,p);
    return paid;
}
