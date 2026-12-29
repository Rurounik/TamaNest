// SPDX-License-Identifier: GPL-3.0-or-later
// Some library calculations repeat for many objects every frame. The PC
// list only selects candidates. No result is assumed from a ROM address.
// A recorded span is confined to local_run: immutable pinned program,
// six data registers, PC, status, shift buffer and checked RAM accesses.
// Any bus access, IRQ change or special timer operation ends the span.
struct Memo {
    static constexpr unsigned max_reads=32,max_writes=64;
    struct Word { H index,value; };
    struct Context {
        U r[6],sr,sb;
        void set(const U *regs,U status,U shift) {
            memcpy(r,regs,sizeof r);
            sr=status&0xffc0;sb=shift;
        }
        bool match(const U *regs,U status,U shift) const {
            return sr==(status&0xffc0) && sb==shift && !memcmp(r,regs,sizeof r);
        }
    };
    struct Entry {
        Context in,out;
        U entry,exit,last,slots;
        int cost;
        unsigned reads,writes;
        Word inputs[max_reads],outputs[max_writes];
    };
    static constexpr unsigned sets=64,ways=3;
    Entry slots[sets][ways];
    // stamp marks a RAM input. stamp+1 marks a word written by the
    // current span. Later reads of that word are internal dependencies.
    H touched[RAM],stamp;
    Entry *log;
    bool overflow;
    unsigned hand[sets];
    H seen[512],period[512];

    void read(U index,H value) {
        if(touched[index]>=stamp)return;
        touched[index]=stamp;
        if(log->reads==max_reads || !index)overflow=true;
        else log->inputs[log->reads++]={H(index),value};
    }
    void write(U index) {
        if(touched[index]==stamp+1)return;
        touched[index]=stamp+1;
        if(log->writes==max_writes || !index)overflow=true;
        else log->outputs[log->writes++].index=H(index);
    }
    void begin(Entry &e) {
        if(stamp>=65532) {memset(touched,0,sizeof touched);stamp=0;}
        stamp+=2;
        log=&e;overflow=false;e.slots=e.reads=e.writes=0;
    }
};
static_assert(sizeof(Memo)<128*1024);
Memo *memo=nullptr;
H candidates[256]={};
U inner_math=0,math_loop=0;
void memo_init() {
    if(!memo)return;
    memset(memo,0,sizeof(Memo));
    static constexpr U sites[][6]={
        {},
        {0x46e8b,0x3ae46,0x55234,0x46f61,0x3bfd8},
        {0x4baa2,0x4bb78,0x5e747,0x35d28,0x3951e},
        {0x43855,0x394c1,0x50656,0x4392b,0x38477}
    };
    // A long matrix calculation frequently straddles the worker's slice.
    // Its inner routine is also reusable when the whole call cannot fit.
    static constexpr U inner[]={0,0x56ac1,0x60140,0x09f61};
    inner_math=inner[model];
    math_loop=sites[model][0]+20;
    draw.add_bp(math_loop);
    // The verified division helper can run without recording scratch RAM.
    if(!draw.ratio)candidates[inner_math&255]=inner_math>>8;
    for(U ip:sites[model])if(ip) {
        // With the direct descriptor helpers, tracing this volatile
        // allocation loop costs more than walking the live entries.
        if(ip==draw.begin[0] && draw.find && draw.ark_alloc && draw.ark_desc &&
           draw.bank[0] && draw.bank[1] && draw.div16)continue;
        candidates[ip&255]=ip>>8;
    }
}

// Called at a guest CALL or a repeatable loop boundary. A miss runs the
// interpreter while logging every RAM input before its first overwrite.
// Cache hits still cost the exact guest instruction count. Never cross a
// worker slice, since a button, timer or radio turn may be pending there.
unsigned reuse(U target,U status,unsigned left) {
    auto &s=*cpu.m_core;
    U *r=s.m_r;
    // Hashing selects a set only. A hit requires every input to match.
    U sp=r[0],key=target^(sp*97);
    if(sp<RAM-6)key^=U(ram[sp+3])*41+U(ram[sp+4])*19;
    // The three menu calls often use the same SP and leading words.
    // Spread their different return PCs across sets. The loop has no
    // return PC in this position, and retains its dedicated hash below.
    if(model!=DV_ARK && sp<RAM-6 && target!=math_loop)key^=ram[sp+2]*(model==DV_25?67u:29u);
    const bool inner=target==inner_math;
    if(target==math_loop && sp<RAM-3)key^=ram[sp+1]*59u+ram[sp+2]*79u;
    if(inner)key^=r[3]*41+r[4]*19;
    unsigned set=(key^(key>>5)^(key>>12))&(Memo::sets-1);
    // Keep the many short-lived inner iterations out of the sets for
    // the large display routines. With the verified D-Ark ratio span
    // the inner routine is never recorded. Use all 64 sets in that case
    // with the same allocation and the same input and slice checks.
    if(inner)set=48+(set&15);
    else if(!draw.ratio && set>=48)set-=32;
    Memo &m=*memo;
    for(auto &e:m.slots[set]) {
        if(!e.slots || e.entry!=target || !e.in.match(r,status,s.m_sb))continue;
        unsigned j=0;
        while(j<e.reads && ram[e.inputs[j].index]==e.inputs[j].value)++j;
        if(j!=e.reads)continue;
        if(e.slots>=left)return 0;
        for(j=0;j<e.writes;j++)ram[e.outputs[j].index]=e.outputs[j].value;
        memcpy(r,e.out.r,sizeof e.out.r);
        r[6]=e.out.sr|(e.exit>>16);r[7]=H(e.exit);s.m_sb=e.out.sb;
        s.m_icount=e.cost;pc=e.last;
        return e.slots;
    }
    // Do not evict useful records to learn the end of a short slice.
    if(left<(inner?300u:900u))return 0;
    // First sightings and requests after six idle periods often represent
    // one-shot allocations. Execute them directly with the normal native helpers.
    // A tag only permits recording next time. It never permits playback.
    if(target==0x394c1 || target==0x3ae46 || target==0x38477) {
        U v=key*2654435769u;
        U i=v>>23;
        H age=H(pace.periods-m.period[i]);
        m.period[i]=H(pace.periods);
        if(m.seen[i]!=H(v) || age>6){m.seen[i]=H(v);return 0;}
    }
    unsigned &hand=m.hand[set];
    auto &e=m.slots[set][hand];
    hand=hand+1==Memo::ways?0:hand+1;
    m.begin(e);
    e.entry=target;e.in.set(r,status,s.m_sb);
    r[6]=(status&0xffc0)|(target>>16);r[7]=H(target);
    // The recording specialization never calls reuse recursively and
    // stops before any external access. Even an uncacheable prefix has
    // already executed, so its instruction count is returned either way.
    const U limit=realtime?std::min(left,4096u):left;
    U used=limit-local_run<true>(limit);
    if(!m.overflow && used>=(inner?90u:180u) && used<limit) {
        e.exit=cpu.pc();e.out.set(r,r[6],s.m_sb);
        e.cost=s.m_icount;e.last=pc;
        for(unsigned j=0;j<e.writes;j++)e.outputs[j].value=ram[e.outputs[j].index];
        e.slots=used;
    }
    return used;
}
