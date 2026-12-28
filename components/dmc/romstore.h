// SPDX-License-Identifier: GPL-3.0-or-later
// Map the immutable SD image in 64 KiB blocks. Only high save sectors
// are guest-writable. Never program the ROM or the firmware's flash.
#pragma once
#include <cstdint>
#include <cstring>
#include <cstdio>
struct SparseRom {
    static constexpr uint32_t total=0x800000u, first=total-0x4000;
    const uint8_t *blocks[128]{};
    uint8_t nv[total-first]{};
    mutable bool fault=false;
    // In small/fragmented PSRAM, keep decoded code pages pinned. A missing
    // non-empty art page is read into the same 64 KiB used for file loading.
    // No evictable pointer is ever handed to the instruction fetch window.
    FILE *file=nullptr;
    uint8_t *scratch=nullptr;
    bool backed[128]{};
    mutable uint16_t cache_tag[16]{};
    const uint8_t *uncached(uint32_t off) const {
        if(!backed[off>>16] || fault) return nullptr;
        unsigned sector=off>>12, slot=sector%16;
        auto buf=scratch+4096*slot;
        if(cache_tag[slot]!=sector+1){
            if(!file || std::fseek(file,long(sector*4096),SEEK_SET) ||
               std::fread(buf,1,4096,file)!=4096){fault=true;return nullptr;}
            cache_tag[slot]=sector+1;
        }
        return buf+(off&4095u);
    }
    uint32_t size() const { return total; }
    const uint8_t *ptr(uint32_t off) const {
        if (off>=total) return nullptr;
        if (off>=first) return nv+(off-first);
        auto p=blocks[off>>16];
        return p ? p+(off&65535u) : uncached(off);
    }
    uint16_t read16(uint32_t off) const {
        const uint8_t *p=ptr(off&~1u);
        uint16_t x=0;
        if(p) std::memcpy(&x,p,2);
        return x;
    }
    uint8_t read8(uint32_t off) const {
        auto p=ptr(off);
        return p ? *p : 0;
    }
    const uint16_t *page_window(uint32_t off) const {
        if(off>=total || backed[off>>16]) return nullptr;
        return reinterpret_cast<const uint16_t*>(ptr(off&~4095u));
    }
    void program_byte(uint32_t off, uint8_t v){
        if(off<first || off>=total){fault=true;return;}
        nv[off-first]&=v;
    }
    void erase_sector(uint32_t off){
        if(off<first || off>=total){fault=true;return;}
        std::memset(nv+((off-first)&~4095u),255,4096);
    }
};
