#include "devil_bridge.h"
#include "devil_eztools.h"
#include "tnx_r38_checkpoint.hpp"
#include "tnx_r39_visual.hpp"
#include "tnx_r48_audio.hpp"
#include <cstdio>
#include <cstdlib>
#include <cerrno>
#include <unistd.h>
#ifdef ESP_PLATFORM
#include "esp_heap_caps.h"
#include "esp_random.h"
#else
#include <random>
#endif
using tnx9::Runtime;
struct devil_session {
    Runtime live, scratch, probe;
    tnx9::R39Visual visual;
    tnx9::R48Audio audio; devil_midi_cb midi=nullptr;
    uint64_t visual_generation=0;
    uint8_t sha[32]{}, bytes[DEVIL_SAVE_BYTES]{}, payload[tnx9::r38_payload]{};
    uint64_t seq=0;
};
static_assert(DEVIL_SAVE_BYTES==tnx9::r38_save_size,"checkpoint ABI");
extern "C" devil_session *devil_open(const uint8_t *image,size_t size,const uint8_t sha[32]) {
    static const uint8_t expected[32]=DEVIL_SHA_INIT;
    if(!image||!sha||size!=DEVIL_ROM_BYTES||std::memcmp(sha,expected,32))return nullptr;
#ifdef ESP_PLATFORM
    void *mem=heap_caps_malloc(sizeof(devil_session),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
#else
    void *mem=std::malloc(sizeof(devil_session));
#endif
    if(!mem)return nullptr;
    auto *d=new(mem) devil_session();
    std::memcpy(d->sha,sha,32);
    if(!d->live.load(image,size)||!d->audio.bind(image,size)){devil_close(d);return nullptr;}
    // Entropy latch only. The TNX program consumes it on cold boot. A
    // restored snapshot replaces all four nibbles before execution.
#ifdef ESP_PLATFORM
    const uint32_t entropy=esp_random();
#else
    const uint32_t entropy=std::random_device{}();
#endif
    for(unsigned n=0;n<4;n++)d->live.ram[0x170+n]=(entropy>>(4*n))&15;
    return d;
}
extern "C" void devil_close(devil_session *d){if(d){d->~devil_session();std::free(d);}}
extern "C" void devil_buttons(devil_session *d,uint8_t keys){d->live.buttons(keys);}
extern "C" void devil_set_speed(devil_session *d,bool fast){d->live.ram[0x174]=fast?0:1;}
extern "C" bool devil_fast(const devil_session *d){return d->live.ram[0x174]==0;}
extern "C" void devil_set_voice(devil_session *d,bool java){d->live.ram[0x175]=java?1:0;}
extern "C" bool devil_java(const devil_session *d){return d->live.ram[0x175]==1;}
extern "C" uint64_t devil_cycles(const devil_session *d){return d->live.cycles;}
extern "C" uint64_t devil_generation(const devil_session *d){return d->visual_generation;}
extern "C" bool devil_visual_ready(const devil_session *d){return d->visual.valid;}
extern "C" const uint32_t *devil_rows(const devil_session *d){return d->visual.rows.data();}
extern "C" uint8_t devil_icons(const devil_session *d){return d->visual.icons;}
static void sample_visual(devil_session *d){if(d->visual.sample(d->live))++d->visual_generation;}
static void publish_midi(devil_session *d){
    tnx9::R48AudioEvent e;
    if(d->midi&&d->audio.sample(d->live,e))d->midi(e.id,e.ticks);
}
extern "C" void devil_set_midi(devil_session *d,devil_midi_cb cb){
    d->midi=cb;d->audio.invalidate();publish_midi(d);
}
extern "C" uint8_t devil_pitch(const devil_session *d){return d->live.tone.enabled()?d->live.tone.pitch():0;}
extern "C" bool devil_eztools(devil_session *d,unsigned cmd){return d && tnx9::devil_ez_apply(d->live,cmd);}
extern "C" bool devil_fault(const devil_session *d){return d->live.fault||d->live.reader.fault();}
extern "C" unsigned devil_pc(const devil_session *d){return d->live.fault?d->live.fault_pc:d->live.pc;}
extern "C" unsigned devil_opcode(const devil_session *d){return d->live.fault_opcode;}
extern "C" unsigned devil_minsp(const devil_session *d){return d->live.minsp;}
extern "C" size_t devil_run(devil_session *d,uint64_t target,devil_tone_cb cb,void *arg){
    size_t n=0;
    while(d->live.cycles<target&&n<128&&!devil_fault(d)){
        uint8_t before=devil_pitch(d); bool ran=d->live.step(target); uint8_t after=devil_pitch(d);
        if(before!=after&&cb)cb(d->live.cycles,after,arg);
        if(d->live.halted && ran){sample_visual(d);publish_midi(d);}
        if(!ran)break;
        ++n;
    }
    return n;
}
static int read_exact(const char *path,uint8_t *b){
    FILE *f=std::fopen(path,"rb");if(!f)return errno==ENOENT?0:-1;
    bool ok=std::fread(b,1,DEVIL_SAVE_BYTES,f)==DEVIL_SAVE_BYTES&&std::fgetc(f)==EOF&&!std::ferror(f);
    if(std::fclose(f)!=0)ok=false;
    return ok?1:-1;
}
extern "C" bool devil_restore(devil_session *d,const char *path){
    uint64_t seq=0;
    if(read_exact(path,d->bytes)!=1||!tnx9::r38_restore(d->live,d->sha,d->bytes,DEVIL_SAVE_BYTES,seq,d->scratch))return false;
    d->seq=seq;d->live.buttons(0);sample_visual(d);d->audio.invalidate();publish_midi(d);return true;
}
/* Only hardware signals and the wall clock live here. The S48 code processes each
 * historical minute. Unusable minutes remain in the saved request count. */
static unsigned d54_read(const Runtime& r,unsigned a,unsigned n){
    unsigned v=0;
    for(unsigned i=0;i<n;i++)v|=unsigned(r.ram[a+i])<<(4*i);
    return v;
}
static void d54_write(Runtime& r,unsigned a,unsigned n,unsigned v){
    for(unsigned i=0;i<n;i++)r.ram[a+i]=(v>>(4*i))&15u;
}
extern "C" void devil_menu_key(devil_session *d){
    if(!d->live.ram[0x109])d->live.ram[0x177]=1;
}
extern "C" void devil_app_resume(devil_session *d){d->live.ram[0x176]=1;}
extern "C" bool devil_take_exit(devil_session *d){
    if(!d->live.halted||!d->live.ram[0x17c])return false;
    d->live.ram[0x17c]=0;return true;
}
extern "C" bool devil_guide(const devil_session *d){
    return d->live.ram[0x17d]==1 && d->live.ram[0x99]==1 && !d->live.ram[0x109];
}
extern "C" bool devil_offline(const devil_session *d){return d->live.ram[0x198]==1;}
extern "C" unsigned devil_pending_minutes(const devil_session *d){return d54_read(d->live,0x18a,4);}
extern "C" void devil_stamp(devil_session *d,uint32_t now){
    d54_write(d->live,0x190,8,devil_offline(d)&&now>=1577836800u?now:0);
}
extern "C" void devil_offline_enable(devil_session *d,bool on,uint32_t now){
    d->live.ram[0x198]=on?1:0;devil_stamp(d,now);
}
extern "C" bool devil_elapsed(devil_session *d,uint32_t now){
    uint32_t prev=d54_read(d->live,0x190,8);
    if(!devil_offline(d)||prev<1577836800u||now<=prev)return true;
    unsigned total=devil_pending_minutes(d)+(now-prev)/60u;
    if(total>65535u)return false;
    d54_write(d->live,0x18a,4,total);devil_stamp(d,now);
    return true;
}
extern "C" unsigned devil_advance(devil_session *d,unsigned cap){
    auto& r=d->live;
    unsigned total=devil_pending_minutes(d),ask=std::min(total,cap);
    if(!ask||!devil_offline(d)||!r.halted||r.keys!=15||r.ram[0x109]||r.ram[0x177]||r.ram[0xd10])return 0;
    d->probe=r;auto& q=d->probe;
    d54_write(q,0xd11,4,ask);q.ram[0xd10]=1;
    for(unsigned i=0;i<=ask&&q.ram[0xd10]<=2;i++)if(!q.run_to_halt())return 0;
    unsigned left=d54_read(q,0xd11,4);
    if((q.ram[0xd10]!=3&&q.ram[0xd10]!=5)||left>=ask)return 0;
    d54_write(q,0xd10,5,0);d54_write(q,0x18a,4,total-ask+left);
    r=q;sample_visual(d);d->audio.invalidate();publish_midi(d);
    return ask-left;
}
extern "C" bool devil_save(devil_session *d,const char *path){
    if(devil_fault(d))return false;
    const uint64_t next=d->seq==UINT64_MAX?1:d->seq+1;
    if(!tnx9::r38_checkpoint(d->live,d->sha,next,d->bytes,sizeof d->bytes,d->payload))return false;
    FILE *f=std::fopen(path,"wb");if(!f)return false;
    bool ok=std::fwrite(d->bytes,1,sizeof d->bytes,f)==sizeof d->bytes;
    if(std::fclose(f)!=0)ok=false;
    if(ok)d->seq=next;
    return ok;
}
extern "C" bool devil_reset_game(devil_session **d,const uint8_t *image,size_t size,const uint8_t sha[32],const char *path){
    if(!d||!*d)return false;
    devil_session *old=*d,*fresh=devil_open(image,size,sha);
    if(!fresh)return false;
    devil_set_speed(fresh,devil_fast(old));devil_set_voice(fresh,devil_java(old));
    for(unsigned i: {0x17du,0x17eu,0x180u,0x181u,0x182u,0x186u,0x198u})fresh->live.ram[i]=old->live.ram[i];
    // Explicit reset discards the current checkpoint; no backup or migration.
    if(std::remove(path)!=0 && errno!=ENOENT){devil_close(fresh);return false;}
    *d=fresh;devil_close(old);return true;
}
/* TamaNest 2026-12-15 (added to Rurounik's bridge): the checkpoint in memory, so TamaNest's own save code (emulator
 * task snapshot, then the ui task writes the file) can carry it; same format as devil_save / devil_restore. */
extern "C" bool devil_snapshot(devil_session *d,uint8_t *out){
    if(devil_fault(d))return false;
    const uint64_t next=d->seq==UINT64_MAX?1:d->seq+1;
    if(!tnx9::r38_checkpoint(d->live,d->sha,next,out,DEVIL_SAVE_BYTES,d->payload))return false;
    d->seq=next;return true;
}
extern "C" bool devil_restore_bytes(devil_session *d,const uint8_t *b){
    uint64_t seq=0;
    if(!tnx9::r38_restore(d->live,d->sha,b,DEVIL_SAVE_BYTES,seq,d->scratch))return false;
    d->seq=seq;d->live.buttons(0);sample_visual(d);d->audio.invalidate();publish_midi(d);return true;
}
/* TamaNest 2026-12-15: the game's RAM, so TamaNest can keep its clock on the board time */
extern "C" uint8_t *devil_ram(devil_session *d){return d->live.ram.data();}
