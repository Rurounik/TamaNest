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
    if(fseek(file,base,SEEK_SET) || !read_file(dst,PAGE)) {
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
