// SPDX-License-Identifier: GPL-3.0-or-later
// O(1) lookup. Page numbers are physical, independent of the guest bank.
// Reserve enough free PSRAM for the display, radio and menu. Use separate
// chunks so a fragmented heap can still provide a useful cache.
static constexpr U group=32,groups=12;
struct Page { U address,used; };
struct Directory {
    Page slots[groups*group];
    H lookup[DV_BYTES/PAGE];
};
Directory *directory=nullptr;
B *chunks[groups]={};
U capacity=0,hand=0,recent=0,reads=0;
B *staging=nullptr;
U staging_bytes=PAGE;
void try_staging() {
    if(staging)return;
    if(fast) {
        staging=fast->card+((-uintptr_t(fast->card))&63u);
        staging_bytes=4096;
        return;
    }
#ifdef ESP_PLATFORM
    // A full 8 KiB bounce buffer used to require 96 KiB free. A smaller
    // DMA window still batches sectors. Reserve the task stacks, UI band
    // and a contiguous allocation for the radio before accepting it.
    constexpr U caps=MALLOC_CAP_INTERNAL|MALLOC_CAP_DMA|MALLOC_CAP_8BIT;
    for(U bytes:{PAGE,PAGE/2,PAGE/4}) {
        if(heap_caps_get_free_size(caps)<bytes+40*1024u)continue;
        auto *p=static_cast<B *>(heap_caps_malloc(bytes,caps));
        if(!p)continue;
        if(heap_caps_get_largest_free_block(caps)>=16*1024u) {
            staging=p;staging_bytes=bytes;break;
        }
        free(p);
    }
#endif
}
U io_ms=0,io_frac=0,io_peak=0;
bool read_file(B *dst,U bytes) {
    // The BSP uses FAT on SDMMC. Give the host driver an aligned internal
    // DMA destination instead of asking it to bounce each PSRAM sector.
    // Retain filesystem handling of fragmentation, seeks and errors.
    if(!staging)return fread(dst,1,bytes,file)==bytes;
    while(bytes) {
        U n=std::min<U>(staging_bytes,bytes);
        if(fread(staging,1,n,file)!=n)return false;
        memcpy(dst,staging,n);dst+=n;bytes-=n;
    }
    return true;
}
#if defined(ESP_PLATFORM) || defined(DV_DIRECT_IO)
int page_fd=-1;
U next_page=~U(0);
#endif
bool read_page(U base,B *dst) {
#if defined(ESP_PLATFORM) || defined(DV_DIRECT_IO)
    if(page_fd>=0) {
        // Keep sequential reads at the current FAT cursor. Pass the
        // aligned internal DMA buffer directly to the VFS on each read.
        if(base!=next_page && ::lseek(page_fd,base,SEEK_SET)!=off_t(base))return false;
        next_page=~U(0);
        U left=PAGE;
        while(left) {
            U take=std::min<U>(left,staging?staging_bytes:PAGE);
            auto n=::read(page_fd,staging?staging:dst,take);
            if(n<=0 || n>int(take))return false;
            if(staging)memcpy(dst,staging,n);
            dst+=n;left-=U(n);
        }
        next_page=base+PAGE;
        return true;
    }
#endif
    return file && !fseek(file,base,SEEK_SET) && read_file(dst,PAGE);
}
bool grow_cache() {
    if(capacity==groups*group)return false;
#ifdef ESP_PLATFORM
    if(capacity>=SLOTS && heap_caps_get_free_size(MALLOC_CAP_SPIRAM)<group*PAGE+1024*1024)
        return false;
#endif
    auto *chunk=static_cast<B *>(memory(group*PAGE));
    if(!chunk)return false;
    chunks[capacity/group]=chunk;
    capacity+=group;
    return true;
}
B *slot_data(U i) {return chunks[i/group]+(i%group)*PAGE;}
const B *page(U a) {
    if(a<PINNED)return boot+a;
    const U base=a&~(PAGE-1);
    auto *slot=directory->slots;
    if(slot[recent].address==base)return slot_data(recent)+(a-base);
    unsigned hit=directory->lookup[a/PAGE];
    if(hit) {
        recent=hit-1;slot[recent].used=++age;
        return slot_data(recent)+(a-base);
    }
    // Cache hits only update replacement metadata. Before reusing
    // any backing memory, retire the read-only texture sources.
    join_video();
    // Second chance eviction runs on misses only. No other requester can
    // replace a page while the owner task is copying a row.
    // After a full pass every slot has an address. Grow at the wrap
    // only, before evicting a useful page. If memory is tight give the
    // existing slots a second chance instead of allocating on every miss.
    if(!hand && slot[0].address && capacity<groups*group) {
        U first=capacity;
        if(grow_cache())hand=first;
    }
    while(slot[hand].used) {
        slot[hand].used=0;
        if(++hand==capacity)hand=0;
    }
    recent=hand;
    if(++hand==capacity)hand=0;
    Page &victim=slot[recent];
    if(victim.address)directory->lookup[victim.address/PAGE]=0;
    victim={};
    B *dst=slot_data(recent);
#ifdef ESP_PLATFORM
    const int64_t start=esp_timer_get_time();
#endif
    if(!read_page(base,dst)) {
        io_error=true;return boot;
    }
#ifdef ESP_PLATFORM
    U duration=U(esp_timer_get_time()-start);
    io_peak=std::max(io_peak,duration);
    io_frac+=duration;io_ms+=io_frac/1000;io_frac%=1000;
#endif
    ++reads;
    victim={base,++age};
    directory->lookup[a/PAGE]=H(recent+1);
    return dst+(a-base);
}

// Optional read-ahead, in the measured idle tail only. Physical page hints
// describe cold-start, selector and evolution working sets. They are never
// used to decide what the guest reads. Each cartridge owns its own cache.
U warm_cursor=0,warm_period=~0u,warm_count=0,warm_peak=0,warm_avg=0;
__attribute__((optimize("Os"),noinline)) bool warm_page() {
    static constexpr H white[]={
            0x9bc,0x0b6,0x0b8,0x0d0,0x14b,0x14c,0x14d,0x14e,0x0f1,0x0e5,0x0e6,0x9bd,
            0x1f2,0x0bf,0x0d4,0x0c5,0x0c2,0x0c0,0x0cd,0x0e3,0x0d6,0x292,0x853,0x854,
            0x84d,0x84b,0x84a,0x851,0x852,0x16b,0x293,0x294,0x909,0x0cf,0x14f,0x152,
            0x153,0x0f8,0x0e4,0x0f0,0x0f9,0x150,0x151,0x0fa,0x0fb,0x0fc,0x0fd,0x0fe,
            0x0f7,0x9be,0x9bf,0x0b7,0x0c3,0x159,0x9c0,0x9c1,0x15d,0x0c1,0x0d7,0x325,
            0x326,0x0ba,0x944,0x102,0x11c,0x11d,0x1ce,0x1cf,0x1d0,0x1d1,0x1d2,0x1e6,
            0x1e7,0x1e8,0x1e9,0x1ea,0x1eb,0x1ec,0x1ed,0x1d3,0x1d4,0x1d5,0x1d6,0x1ee,
            0x1d7,0x1d8,0x1d9,0x1da,0x1db,0x1dc,0x1dd,0x1de,0x1df,0x1e0,0x945,0x1e1,
            0x1e2,0x1e3,0x1e4,0x1e5,0x9ce,0x0bb,0x1b8,0x1bb,0x1bc,0x1bd,0x1b9,0x15f,
            0x946,0x1ba,0x9cf,0x1f5,0x1f6,0x947,0x1ff,0x200,0x201,0x327,0x328,0x948,
            0x9d0,0x1f7,0x096,0x097,0x098,0};
    static constexpr H d3[]={
            0x0a1,0x0dd,0xca5,0x0de,0x1f5,0x0f8,0x0fc,0x106,0x247,0x248,0x249,0x24a,
            0x24b,0x129,0x121,0x123,0x0a2,0xca6,0x1f2,0x0ea,0x102,0x0f1,0x0ee,0x0ec,
            0x0fa,0x11d,0x107,0x20e,0x20f,0x78c,0x78d,0x9ab,0x9ac,0x9ad,0x9ae,0x262,
            0x120,0x218,0x219,0x126,0x21a,0x21b,0x21c,0x21d,0x216,0x217,0xca7,0x0df,
            0x0f2,0x10c,0x3c3,0x3c4,0xca8,0x10e,0x459,0x45a,0x0e3,0xcc7,0x0e4,0x0fd,
            0x10a,0x211,0x212,0xcc8,0x173,0x2d7,0x2d8,0x11a,0xcfe,0x10d,0x3ee,0x3ef,
            0x3f0,0xcff,0xcc9,0x131,0x132,0x133,0x134,0x135,0x2b6,0x2b7,0x2b8,0x2b9,
            0x2ba,0x2bb,0x2bc,0x101,0x10b,0x36f,0x2bd,0x2be,0x2bf,0x2c0,0x2c1,0xcca,
            0x2c2,0x2c3,0x2c4,0x2c5,0x2c6,0x2c7,0x2c8,0x0e5,0x0fe,0x2f4,0x2ed,0x2ee,
            0x2de,0x2df,0x2e0,0x2ef,0x2f0,0x2f5,0x2dd,0x2e1,0x2e2,0x2e3,0x2f6,0x2e4,
            0x2e5,0x2e6,0x2f7,0x2e7,0x2e8,0x2e9,0x2ea,0x2eb,0x2ec,0x264,0xd10,0xccb,
            0xd11,0xccc,0x110,0x4bd,0x4be,0x4bf,0x2d9,0x12b,0xccd,0x2f1,0x11b,0x831,
            0x832,0x833,0x834,0x835,0x836,0x837,0xcce,0x838,0x839,0x83a,0x83b,0x83c,
            0x83d,0x83e,0x83f,0x840,0x841,0xccf,0x842,0x843,0x0e6,0x0ff,0x889,0x88a,
            0x88b,0x88c,0x310,0x311,0x45b,0xd00,0x888,0xcd0,0x312,0x313,0x314,0x315,
            0xcd1,0};
    static constexpr H ark[]={
            0x125,0x126,0x1f5,0x145,0x146,0x157,0x14f,0x4b3,0x4b4,0x166,0x16a,0x169,
            0x167,0x16e,0x4b5,0x4b6,0x4b7,0x4b8,0x4b9,0x0bf,0x128,0x1f6,0x1f2,0x124,
            0x132,0x14c,0x139,0x136,0x134,0x142,0x163,0x155,0x32d,0xa7e,0xa7f,0xa7b,
            0xa7c,0xa7d,0xa80,0xa81,0x4d1,0x473,0x474,0x165,0x150,0x16f,0x19a,0x4d2,
            0xbe0,0xd6f,0x32e,0x32f,0x1d9,0x18b,0x18c,0x1cb,0x168,0xd70,0x19c,0xd71,
            0xd72,0xd73,0xd74,0xd75,0xd76,0x14b,0xa3c,0xa3d,0xa3e,0x46c,0x46d,0xdb4,
            0xdb5,0xdb6,0xdb7,0xdb8,0xdb9,0xdba,0};
    const H *plan=model==DV_25?white:model==DV_D3?d3:ark;
    while(plan[warm_cursor] && directory->lookup[plan[warm_cursor]])++warm_cursor;
    const U index=plan[warm_cursor];
    if(!index) {warm_cursor=~0u;return false;}
    Page *slots=directory->slots;
    if(!hand && slots[0].address) {
        U first=capacity;
        if(!grow_cache()){warm_cursor=~0u;return false;}
        hand=first;
    }
    // Never evict or modify a texture lent to the compositor. Preserve
    // unallocated space for demand reads when the cache approaches its cap.
    if(slots[hand].address || (capacity==groups*group && hand+16>=capacity)) {
        warm_cursor=~0u;return false;
    }
    if(!read_page(index*PAGE,slot_data(hand))) {
        if(file)clearerr(file);
        warm_cursor=~0u;return false;
    }
    slots[hand]={index*PAGE,0};
    directory->lookup[index]=H(hand+1);
    if(++hand==capacity)hand=0;
    ++warm_count;++warm_cursor;
    return true;
}
