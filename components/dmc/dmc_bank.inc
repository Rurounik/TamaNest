// SPDX-License-Identifier: GPL-3.0-or-later
// Included by dmc.cpp. Word offsets are relative to the cartridge's 9876 record.
// Each pair of partners starts at +4. Only the second record is transferable.
namespace {
struct DbLayout {
    uint32_t table; // species table, word address
    uint8_t stride, species, backup, sum, album, column, visible;
};
constexpr DbLayout bank_layouts[] = {
    {0x8bd5,17,18,22,44, 0, 0, 0}, {0x8ac8,17,18,22,44, 0, 0, 0},
    {0x8eac,17,20,22,44, 0, 0, 0}, {0x8dbc,17,19,22,44, 0, 0, 0},
    {0x8dd1,17,19,22,44, 0, 0, 0}, {0xa664,22,34,26,63,54, 0, 0},
    {0x9454,18,38,22,51, 0, 0, 0}, {0x132ba,24,28,27,70,57,11,61},
    {0x1009f,18,33,22,58,45,13,49}, {0x1009f,18,32,22,58,45,13,49},
    {0x1009f,18,32,22,58,45,13,49}, {0x1009f,18,32,22,58,45,13,49},
    {0x1009f,18,32,22,58,45,13,49}, {0x1009f,18,32,22,58,45,13,49},
    {0x10e68,19,31,22,58,45,13,49}, {0x10e68,19,31,22,58,45,13,49},
    {0x13c98,23,57,25,66,52,13,56},
    {0x8bd5,17,18,22,44, 0, 0, 0}, // legacy Ver.1 mod
    {0x10e4c,21,32,21,56,43,13,47}, // Celestial Walker
    {0x10e12,21,33,21,56,43,13,47}, // Astral Sentinel
};
static_assert(sizeof(bank_layouts)/sizeof(DbLayout)==DB_EDITIONS);
// The legacy MOD shares an engine. Color 20th uses native storage.
static_assert(sizeof(editions)/sizeof(Edition)==DB_EDITIONS);
static constexpr bool bank_sane() {
    for(auto b:bank_layouts) {
        if(b.species>64 || b.backup<5 || b.backup-4>DB_WORDS || b.sum>=72) return false;
        if(b.album && (b.album<2*b.backup-4 || b.album+(b.species+15)/16>=b.sum)) return false;
        if(b.visible && (b.visible<b.album+4 || b.visible+(b.species+15)/16>=b.sum))return false;
    }
    return true;
}
static_assert(bank_sane());
const DbLayout &bank_layout(const Dmc *d) {return bank_layouts[d->bank_edition-1];}
uint16_t bank_sum(const uint16_t *r,unsigned count) {
    uint16_t total=0;
    for(unsigned i=0;i<count;i++) total=uint16_t(total+r[i]);
    return total;
}
unsigned bank_bit(Dmc *d,const DbLayout &b,unsigned id) {
    return b.column ? d->rom.read16(2*(b.table+id*b.stride+b.column)) : id;
}
uint32_t bank_index(Dmc *d,uint32_t base,unsigned id) {
    uint32_t pos=base+4*id;
    return d->rom.read16(pos)|(uint32_t(d->rom.read16(pos+2))<<16);
}
bool bank_header(const uint16_t *p,const DbLayout &b) {
    return p[0]==0x9876 && p[b.sum-1]==0xfedc && p[4]<b.species &&
           (p[b.backup]==DB_EMPTY || p[b.backup]<b.species);
}
bool bank_mirrors(const Dmc *d,const uint16_t *p,const DbLayout &b) {
    // The two native flash records may predate live clock and stat changes.
    // Require the backup itself to agree. Do not copy one active over the other.
    for(unsigned off:{0x1000u,0x2000u}){
        uint16_t mirror[72];
        std::memcpy(mirror,d->rom.nv+off,(b.sum+1)*2u);
        if(!bank_header(mirror,b) || bank_sum(mirror,b.sum)!=mirror[b.sum] ||
           std::memcmp(mirror+b.backup,p+b.backup,2u*(b.backup-4)))return false;
    }
    return true;
}
void bank_change(uint16_t *p,const DbLayout &b,const DbPet &pet,bool to_rom,
                 unsigned bit,unsigned edition) {
    auto slot=p+b.backup;
    if(to_rom) {
        std::memcpy(slot,pet.words,2u*pet.count);
        if(b.album) {
            // Keep each acquired ID, including the three alternate forms.
            // With a different active partner the 31-page native album reads
            // the preceding base ID for Whispered, Medium and Mervamon.
            const bool shared=(edition==DB_PENC8 && bit==22) ||
                              (edition==DB_PENC9 && (bit==25 || bit==28));
            for(unsigned i=bit-unsigned(shared);i<=bit;i++) {
                const uint16_t mask=uint16_t(1u<<(i%16));
                p[b.album+i/16]|=mask;
                if(b.visible)p[b.visible+i/16]|=mask;
            }
        }
    } else {
        // Native empty-record values, including egg template and unused Xros partner.
        std::memset(slot,0,2u*pet.count);
        slot[0]=DB_EMPTY;
        bool grouped=b.backup==25 || b.backup==27;
        slot[grouped?2:1]=1;
        slot[grouped?4:3]=edition==7 ? 99 : (edition==5 ? 4 : 5);
        slot[b.backup==21?15:16]=edition==7 ? 2 : 10;
        if(grouped)slot[14]=10;
        else if((edition>=9 && edition<=16) || b.backup==21)slot[13]=10;
        if(edition==8)slot[18]=DB_EMPTY;
    }
    p[b.sum]=bank_sum(p,b.sum);
}
}
unsigned dmc_bank_count(unsigned edition) {
    return edition && edition<=DB_EDITIONS ? bank_layouts[edition-1].species : 0;
}
const char *dmc_bank_name(unsigned edition) {
    if(!edition || edition>DB_EDITIONS)return "ALL";
    return edition==DB_MOD ? "DMC MOD" : editions[edition-1-(edition>DB_MOD)].title;
}
bool dmc_bank_valid(const DbPet *p) {
    if(!p || p->words[0]>=dmc_bank_count(p->edition))return false;
    const auto &b=bank_layouts[p->edition-1];
    return p->count==b.backup-4 && !(p->words[(b.backup==25 || b.backup==27)?2:1]&1u);
}
uint64_t dmc_bank_seen(const Dmc *d){return d->bank_seen;}
void dmc_bank_ack(Dmc *d){d->bank_seen=0;}
DbInfo dmc_bank_info(Dmc *d) {
    DbInfo info{};
    if(!d->bank_edition) return info; // paired 20th saves use their own eight-slot store
    const auto &b=bank_layout(d);
    info.backup.edition=d->bank_edition;
    info.backup.count=uint8_t(b.backup-4);
    info.backup.words[0]=DB_EMPTY;
    info.has_album=b.album!=0;
    const auto m=layout(*d->ed);
    auto r=d->g.ram, p=r+m.pet;
    if(!d->good() || !bank_header(p,b))return info;
    uint64_t used=0;
    for(unsigned i=0;i<b.species;i++){
        unsigned bit=bank_bit(d,b,i);
        if(bit>=b.species || (used&(uint64_t(1)<<bit)))return info;
        used|=uint64_t(1)<<bit;
        if(b.album && (p[b.album+bit/16]&(1u<<(bit%16))))info.album|=uint64_t(1)<<i;
    }
    if(!d->good())return info;
    std::memcpy(info.backup.words,p+b.backup,2u*info.backup.count);
    info.readable=info.backup.words[0]==DB_EMPTY || dmc_bank_valid(&info.backup);
    info.observed=d->bank_seen;
    if(p[1] && !(p[m.flag]&1u) && r[m.home]==4)info.observed|=uint64_t(1)<<p[4];
    const auto h=r+m.home;
    bool home=h[0]==4 && h[1]==4 && !h[2] && !h[3] && !r[m.cursor];
    bool egg=h[0]==3 && h[1]==3 && h[2]==h[3] && (p[m.flag]&1);
    // The last flash command can remain latched long after its final byte.
    // Refuse pending SPI traffic, not a finished page program.
    bool writing=d->g.m_spi_tx_armed || d->g.m_tx_fifo_entries!=0;
    info.ready=info.readable && (home || egg) && !r[m.debug_pending] &&
        !writing && !dmc_pins(d).service && !d->settings_us && bank_mirrors(d,p,b);
    return info;
}
bool dmc_bank_art(Dmc *d,unsigned id,DbArt *art) {
    if(!d->bank_edition) return false;
    const auto &b=bank_layout(d);
    if(!art || id>=b.species || !d->good())return false;
    const unsigned sprite=d->rom.read16(2*(b.table+id*b.stride));
    const uint32_t base=(d->ed->blit || d->ed->calls==3 || d->c.penc_byte_sprites()) ? 0x80000u : 0x400000u;
    if(sprite<128 || sprite>2045)return false;
    uint32_t offset=bank_index(d,base,sprite);
    if((offset&1) || offset<4096 || offset>SparseRom::first-base-sizeof(*art) ||
       bank_index(d,base,sprite+1)!=offset+2*DB_PIXELS ||
       bank_index(d,base,sprite+2)!=offset+sizeof(*art))return false;
    for(unsigned f=0;f<2;f++) {
        unsigned solid=0;
        for(unsigned i=0;i<DB_PIXELS;i++) {
            uint16_t c=d->rom.read16(base+offset+2*(f*DB_PIXELS+i));
            art->frame[f][i]=c;
            solid+=c!=0x07e0;
        }
        if(!solid || solid==DB_PIXELS)return false;
    }
    return d->good();
}
size_t dmc_bank_size(void){return sizeof(Saved);}
static const void *bank_prepare_move(Dmc *d,const DbPet *outgoing,const DbPet *incoming) {
    // Validate the complete records shown to the player. A swap never clears
    // the ROM first and cannot be used to bypass the empty-backup check.
    if(!d || (!outgoing && !incoming))return nullptr;
    for(const auto *p:{outgoing,incoming})
        if(p && (!dmc_bank_valid(p) || d->bank_edition!=p->edition))return nullptr;
    const auto info=dmc_bank_info(d);
    if(!info.ready || (outgoing ? std::memcmp(&info.backup,outgoing,sizeof(*outgoing))!=0 :
        info.backup.words[0]!=DB_EMPTY))return nullptr;
    const bool to_rom=incoming!=nullptr;
    const auto *pet=to_rom ? incoming : outgoing;
    const auto &b=bank_layout(d);
    unsigned bit=bank_bit(d,b,pet->words[0]);
    if(bit>=b.species || !d->good())return nullptr;
    auto &s=*d->save;
    d->capture(s);
    bank_change(s.ram+layout(*d->ed).pet,b,*pet,to_rom,bit,pet->edition);
    for(unsigned off:{0x1000u,0x2000u}){
        uint16_t mirror[72];
        std::memcpy(mirror,s.nv+off,(b.sum+1)*2u);
        bank_change(mirror,b,*pet,to_rom,bit,pet->edition);
        std::memcpy(s.nv+off,mirror,(b.sum+1)*2u);
    }
    s.checksum=s.digest();
    return &s;
}
const void *dmc_bank_prepare(Dmc *d,const DbPet *pet,bool to_rom) {
    return bank_prepare_move(d,to_rom ? nullptr : pet,to_rom ? pet : nullptr);
}
const void *dmc_bank_prepare_swap(Dmc *d,const DbPet *outgoing,const DbPet *incoming) {
    if(!outgoing || !incoming)return nullptr;
    return bank_prepare_move(d,outgoing,incoming);
}
bool dmc_bank_apply(Dmc *d,const void *prepared) {
    const auto &s=*d->save;
    if(!d->bank_edition || prepared!=&s || s.checksum!=s.digest() || d->deadline!=s.deadline)return false;
    const auto &b=bank_layout(d);
    const unsigned pos=layout(*d->ed).pet;
    // Only transfer the mutable suffix. Never write the live partner or replace the CPU.
    std::memcpy(d->g.ram+pos+b.backup,s.ram+pos+b.backup,2u*(b.sum+1-b.backup));
    for(unsigned off:{0x1000u,0x2000u})
        std::memcpy(d->rom.nv+off+2*b.backup,s.nv+off+2*b.backup,2u*(b.sum+1-b.backup));
    return true;
}
