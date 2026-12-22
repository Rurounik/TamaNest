// SPDX-License-Identifier: GPL-3.0-or-later
// TamaNest PIX5. The guest may erase its own flash. The source SPI file is
// read-only. Only the sectors it changed travel with its CPU/RAM snapshot.
#include "pix_cart.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef ESP_PLATFORM
#include "esp_heap_caps.h"
static void *alloc_ps(size_t n) {
    return heap_caps_calloc(1, n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
}
static void *boot_ram(void) {
    void *b = NULL;
    if (heap_caps_get_free_size(MALLOC_CAP_INTERNAL) > PIX_BOOT_BYTES + 84u * 1024u)
        b = heap_caps_malloc(PIX_BOOT_BYTES, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    return b ? b : alloc_ps(PIX_BOOT_BYTES);
}
#else
static void *alloc_ps(size_t n) { return calloc(1,n); }
static void *boot_ram(void) { return alloc_ps(PIX_BOOT_BYTES); }
#endif

extern uint32_t *pix_pal_mem;
extern uint32_t crc32_update(uint32_t crc, const void *data, uint32_t n);
enum { PAGE = 4096, CODE_END = 273, SECTORS = PIX_FLASH_PAGES, SAVE_MAGIC = 0x31585054 };
#ifndef PX_CACHE_PAGES
#define PX_CACHE_PAGES 480
#endif
_Static_assert(PX_CACHE_PAGES > CODE_END, "PIX cache must fit code");
typedef struct {
    uint32_t magic, id, timestamp, count;
    uint32_t crc;
} Header;
struct PxCart {
    FILE *rom;
    char save[160];
    PxResult error;
    bool started;
    uint8_t *fast;
    unsigned fast_count;
    unsigned resident, hand, next_page, reads;
    // Both known builds read the same contiguous 56 KiB table on FEED.
    unsigned food, fridge, journal;
    uint8_t *page[SECTORS], *camera, *boot;
    void *state;
    uint32_t offset[SECTORS], page_crc[SECTORS];
    uint8_t scratch[PAGE];
};
static bool read_all(FILE *f, void *p, size_t n) { return fread(p, 1, n, f) == n; }
static bool write_all(FILE *f, const void *p, size_t n) { return fwrite(p, 1, n, f) == n; }
static int put_state(void *f, const void *p, uint32_t n) { return !write_all(f, p, n); }
static int get_state(void *f, void *p, uint32_t n) { return !read_all(f, p, n); }
static bool stored_page(PxCart *c, FILE *f, unsigned n, uint8_t *p) {
    return f && fseek(f, (long)c->offset[n], SEEK_SET) == 0 && read_all(f, p, PAGE)
        && crc32_update(n, p, PAGE) == c->page_crc[n];
}
static uint8_t *load_page(void *ctx, uint32_t n) {
    PxCart *c = ctx;
    if (n >= SECTORS || c->error) return NULL;
    if (c->page[n]) return c->page[n];
#ifdef ESP_PLATFORM
    // Both backing stores always fill the entire page before publishing it.
    uint8_t *p = heap_caps_malloc(PAGE, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
#else
    uint8_t *p = malloc(PAGE);
#endif
    if (!p) { c->error = PX_MEMORY; return NULL; }
    ++c->reads;
    bool ok;
    if (c->offset[n]) {
        FILE *s = fopen(c->save, "rb");
        ok = stored_page(c, s, n, p);
        if (s) fclose(s);
    } else {
        ok = (n==c->next_page || !fseek(c->rom, (long)n*PAGE, SEEK_SET)) && read_all(c->rom,p,PAGE);
        c->next_page=n+1;
    }
    if (!ok) { free(p); c->error = PX_SD; return NULL; }
    c->resident++;
    return c->page[n] = p;
}
static uint8_t *new_ram(void *ctx) {
    uint8_t *p = alloc_ps(PAGE);
    if (!p) ((PxCart *)ctx)->error = PX_MEMORY;
    return p;
}
// Profiled with both Sonix images in the room, keyboard, icon grid
// and Explore. Give the guest stack, scheduler and interpreter's most
// frequently fetched program banks stable, distinct slots. No aliases
// or shadow copies to synchronise on wake, snapshot or self-modification.
static const uint32_t hot_pages[]={
    0x30010000,0x4000,0x5000,0,0x2000,0x30011000,0x30001000,
    0x18010000,0x18011000,0x1000,0x18012000,0x18014000,0x6000,0xa000
};
static uint8_t *fast_slot(PxCart *c,uint32_t addr) {
    for (unsigned i=0;i<c->fast_count;i++)
        if (hot_pages[i]==addr) return c->fast+i*PAGE;
    return NULL;
}
static uint8_t *new_ram_at(void *ctx,uint32_t addr) {
    uint8_t *slot=fast_slot(ctx,addr);
    if(slot) return memset(slot,0,PAGE);
#ifdef ESP_PLATFORM
    // The stack and small frequently accessed sprite structures live here.
    // Keep at least 84 KiB free for DMA, the task stacks and the codec.
    const unsigned caps=MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;
    // The guest scheduler and camera IRQ structures share these two
    // working pages. Keep the same internal-heap floor as the stack.
    bool hot=addr-0x18000000u<0x40000u || addr-0x30000000u<0x2000u;
    if (hot && heap_caps_get_free_size(caps)>84u*1024u+PAGE) {
        uint8_t *p=heap_caps_calloc(1,PAGE,caps);
        if(p)return p;
    }
#endif
    return new_ram(ctx);
}
static void free_ram(void *ctx, uint8_t *p) {
    PxCart *c=ctx;
    if ((uintptr_t)p-(uintptr_t)c->fast >= c->fast_count*PAGE) free(p);
}

// Keep the menu pages inside the normal cache budget. The last few
// sectors are the toy's writable journal, consulted just before FEED.
// There is only one copy of each page. Guest erases and writes still
// go to that copy, and restoration always takes precedence over the SPI.
static bool menu_page(const PxCart *c,unsigned n) {
    return n-c->food < 14u || n==c->fridge || n>=c->journal;
}
static bool prefetch_page(PxCart *c,unsigned n) {
    if(c->page[n])return true;
    if(c->resident>=PX_CACHE_PAGES)return false;
#ifdef ESP_PLATFORM
    if(heap_caps_get_free_size(MALLOC_CAP_SPIRAM)<640u*1024u)return false;
#endif
    // Optional prefetch. Retry on demand with normal error handling.
    if(load_page(c,n))return true;
    c->error=PX_OK;c->next_page=SECTORS;
    return false;
}
static void warm_menu(PxCart *c) {
    for(unsigned n=c->food;n<SECTORS;n++)
        if(menu_page(c,n) && !prefetch_page(c,n))return;
    // Cold-resume reads seen in Go Out -> Explore and after Fridge.
    // These may be evicted normally. Limit the extra load to 60 KiB.
    static const uint16_t party[]={629,748,749,775,796,798,885,894,895,1085,0};
    static const uint16_t wave2[]={619,620,699,700,726,747,749,821,830,831,867,868,869,872,873,0};
    const uint16_t *p=pix_rom_id()==PIX_ROM_ID_PARTY?party:wave2;
    for(;*p;p++)if(!prefetch_page(c,*p))return;
}
// Evict only between frames. Reads can be holding more than one page in
// the interpreter, display or blitter. Program pages are always resident.
static void trim(PxCart *c) {
    unsigned limit = PX_CACHE_PAGES;
#ifdef ESP_PLATFORM
    // Keep space for live RAM growth, the display palette and SD saves.
    if (c->resident>320 && heap_caps_get_free_size(MALLOC_CAP_SPIRAM)<512u*1024u)
        limit = 320;
#endif
    if (c->resident <= limit) return;
    const unsigned goal = limit - 24;
    int dirty=pix_flash_dirty((int)c->hand);
    for (unsigned k = CODE_END; k < SECTORS && c->resident > goal; k++) {
        if (c->hand >= SECTORS) {
            c->hand=CODE_END;
            dirty=pix_flash_dirty(CODE_END);
        }
        unsigned n = c->hand++;
        if (dirty==(int)n) { dirty=pix_flash_dirty(dirty+1); continue; }
        if (!c->page[n] || menu_page(c,n)) continue;
        pix_flash_forget(n);
        free(c->page[n]); c->page[n] = NULL; c->resident--;
    }
}
static uint32_t timestamp(int64_t t) {
    return t >= 1577836800 && t <= UINT32_MAX ? (uint32_t)t : 0;
}
static PxResult restore(PxCart *c, int64_t now) {
    FILE *f = fopen(c->save, "rb");
    if (!f && errno == ENOENT) {
        // FAT cannot rename onto an existing file. Recover the last complete
        // checkpoint if power failed between the two renames.
        char old[168]; snprintf(old,sizeof old,"%s.pxo",c->save);
        f = fopen(old,"rb");
        if (!f) return errno == ENOENT ? PX_OK : PX_SD;
        fclose(f);
        if (rename(old,c->save) != 0) return PX_SD;
        f = fopen(c->save,"rb");
    }
    if (!f) return PX_SD;
    Header h;
    PxResult result = PX_SAVE;
    if (!read_all(f,&h,sizeof h) || h.magic != SAVE_MAGIC || h.id != pix_rom_id()
        || h.count > SECTORS || h.crc != crc32_update(0,&h,16)) goto end;
    for (uint32_t i = 0; i < h.count; i++) {
        uint32_t rec[2];
        if (!read_all(f,rec,sizeof rec)) goto end;
        uint32_t n = rec[0];
        if (n >= SECTORS || c->offset[n] || !read_all(f,c->scratch,PAGE)
            || crc32_update(n,c->scratch,PAGE) != rec[1]) goto end;
        c->offset[n] = sizeof h + i*(PAGE+8) + 8;
        c->page_crc[n] = rec[1];
        if (c->page[n]) memcpy(c->page[n],c->scratch,PAGE);
    }
    if (pix_state_load(get_state,f) || fgetc(f) != EOF || ferror(f)) goto end;
    if (h.timestamp && timestamp(now) > h.timestamp) {
        int64_t elapsed = now - h.timestamp;
        pix_set_clock(pix_clock() + elapsed * PIX_TICKS_PER_SECOND);
    }
    pix_buttons(0);
    result = PX_OK;
end:
    fclose(f);
    return c->error ? c->error : result;
}
PxResult px_open(PxCart **out, const char *path, uint32_t fp, const char *save,
                 uint32_t sample_rate, int64_t now) {
    return px_open_with_ram(out,path,fp,save,sample_rate,now,NULL,0);
}
PxResult px_open_with_ram(PxCart **out, const char *path, uint32_t fp, const char *save,
                          uint32_t sample_rate, int64_t now, void *ram, unsigned bytes) {
    *out = NULL;
    if (!px_id(fp)) return PX_UNKNOWN;
    PxCart *c = alloc_ps(sizeof *c);
    if (!c) return PX_MEMORY;
    *out = c;
    if (ram && !((uintptr_t)ram&3)) {
        c->fast=ram;
        c->fast_count=bytes/PAGE;
        if (c->fast_count>sizeof hot_pages/sizeof *hot_pages)
            c->fast_count=sizeof hot_pages/sizeof *hot_pages;
    }
    c->hand = CODE_END;
    c->next_page = SECTORS;
    if (strlen(save) >= sizeof c->save || !strcmp(save,path)) return PX_SD;
    strcpy(c->save,save);
    c->rom = fopen(path,"rb");
    if (!c->rom) return PX_SD;
    if (fseek(c->rom,0,SEEK_END) || ftell(c->rom) != PIX_FLASH_BYTES ||
        fseek(c->rom,0,SEEK_SET) || !read_all(c->rom,c->scratch,8) ||
        memcmp(c->scratch,"SNC7320A",8)) return PX_UNKNOWN;
#ifdef ESP_PLATFORM
    c->state = heap_caps_aligned_calloc(8,1,pix_state_bytes(),MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
#else
    c->state = alloc_ps(pix_state_bytes());
#endif
    c->boot = boot_ram();
    c->camera = alloc_ps(PIX_CAM_W*PIX_CAM_H*2);
    pix_pal_mem = alloc_ps(8192*sizeof(uint32_t));
    if (!c->state || !c->boot || !c->camera || !pix_pal_mem) return PX_MEMORY;
    PixHost h = { .ctx=c, .flash_page=load_page, .ram_page=new_ram,
                  .ram_free=free_ram, .ram_page_at=new_ram_at, .state=c->state, .audio_rate=sample_rate };
    for (unsigned i=0;i<PIX_BOOT_BYTES/PAGE;i++) h.boot_pages[i]=fast_slot(c,i*PAGE);
    pix_camera_fps(4);
    if (pix_init(&h,c->boot,timestamp(now))) return PX_MEMORY;
    c->started = true;
    if (c->error) return c->error;
    if (pix_rom_id() != px_id(fp)) return PX_UNKNOWN;
    // The first power-up copies this entire window. Finish reading the
    // sequential run under the loading screen instead of stalling frame 1.
    for (uint32_t n=33; n<CODE_END; n++)
        if (!load_page(c,n)) return c->error;
    pix_drop_cache_ram(1);
    px_solid(c,0x75DE);
    c->food=fp==PX_FP_PARTY ? 649 : 639;
    c->fridge=fp==PX_FP_PARTY ? 839 : 782;
    c->journal=fp==PX_FP_PARTY ? 2044 : 2046;
    PxResult result=restore(c,now);
    if (result==PX_OK) warm_menu(c);
    return result;
}
void px_camera(PxCart *c, const uint16_t *rgb, int w, int h) {
    pix_camera_from_rgb565(c->camera,rgb,w,h);
    pix_set_camera(c->camera);
}
void px_solid(PxCart *c, uint16_t colour) { px_camera(c,&colour,1,1); }
PxResult px_status(const PxCart *c) { return c->error; }
unsigned px_page_reads(const PxCart *c) { return c->reads; }
unsigned px_resident(const PxCart *c) { return c->resident; }
PxResult px_frame(PxCart *c, unsigned keys) {
    if (c->error) return c->error;
    pix_buttons(keys);
    int reason = pix_frame();
    if (!c->error && reason) c->error = PX_CPU;
    if (!c->error && pix_stat(PIX_STAT_RAM_PAGES_LOST)) c->error = PX_MEMORY;
    if (!c->error) trim(c);
    return c->error;
}
void px_close(PxCart *c) {
    if (!c) return;
    if (c->started) pix_shutdown();
    if (c->rom) fclose(c->rom);
    for (unsigned n=0;n<SECTORS;n++) free(c->page[n]);
    free(pix_pal_mem); pix_pal_mem=NULL;
    free(c->state); free(c->boot); free(c->camera); free(c);
}

static bool checkpoint(PxCart *c, int64_t now, const char *dest) {
    if (!c || !c->started || c->error) return false;
    const bool primary=dest==NULL;
    if (primary) dest=c->save;
    else {
        if (!*dest || strlen(dest)>=sizeof c->save || !strcmp(dest,c->save)) return false;
        FILE *prev=fopen(dest,"rb");
        if (prev) { fclose(prev); return false; }
        if (errno!=ENOENT) return false;
    }
    char tmp[168], old[168];
    snprintf(tmp,sizeof tmp,"%s.pxt",dest);
    snprintf(old,sizeof old,"%s.pxo",c->save);
    Header h = {SAVE_MAGIC,pix_rom_id(),timestamp(now),0,0};
    // Stage the new index separately. A full SD card must not invalidate
    // reads from the previously committed file.
    uint32_t *index = alloc_ps(2 * SECTORS * sizeof(uint32_t));
    if (!index) return false;
    uint32_t *checks = index + SECTORS;
    bool ok = false;
    FILE *from = fopen(c->save,"rb");
    bool existed = from != NULL;
    if (!from && errno != ENOENT) goto end;
    FILE *to = fopen(tmp,"wb");
    if (!to) goto end;
    int dirty = pix_flash_dirty(0);
    for (int n=0; n<SECTORS; ++n) {
        if (n == dirty || c->offset[n]) {
            index[n] = sizeof h + h.count*(PAGE+8) + 8;
            ++h.count;
        }
        if (n == dirty) dirty = pix_flash_dirty(n+1);
    }
    h.crc = crc32_update(0,&h,16);
    ok = write_all(to,&h,sizeof h);
    for (unsigned n=0; ok && n<SECTORS; ++n) if (index[n]) {
        const uint8_t *p = c->page[n];
        if (!p) {
            if (!c->offset[n] || !stored_page(c,from,n,c->scratch)) { ok=false; break; }
            p = c->scratch;
        }
        checks[n] = crc32_update(n,p,PAGE);
        uint32_t rec[2]={n,checks[n]};
        ok = write_all(to,rec,sizeof rec) && write_all(to,p,PAGE);
    }
    if (ok) ok = pix_state_save(put_state,to)==0 && !fflush(to) && !ferror(to);
    if (fclose(to)) ok=false;
    if (from) { fclose(from); from=NULL; }
    if (!ok) { remove(tmp); goto end; }
    // Exports contain the same snapshot, including evicted save pages.
    // Never rebase the live index, discard dirty bits or rotate the primary.
    if (!primary) {
        ok=rename(tmp,dest)==0;
        if (!ok) remove(tmp);
        goto end;
    }
    if (existed) {
        remove(old);
        if (rename(c->save,old)) { remove(tmp); ok=false; goto end; }
    }
    if (rename(tmp,c->save)) {
        if (existed) rename(old,c->save);
        ok=false;
        goto end;
    }
    if (existed) remove(old);
    memcpy(c->offset,index,sizeof c->offset);
    memcpy(c->page_crc,checks,sizeof c->page_crc);
    for (int n=pix_flash_dirty(0); n>=0; n=pix_flash_dirty(n+1)) pix_flash_clean(n);
    trim(c);
end:
    if (from) fclose(from);
    free(index);
    return ok;
}

bool px_save(PxCart *c, int64_t now) { return checkpoint(c,now,NULL); }
bool px_export(PxCart *c, const char *path, int64_t now) {
    return path && checkpoint(c,now,path);
}
