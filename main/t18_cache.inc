/* 2026-12-03: extra internal RAM pieces for the T18 translator's code (the owner's session runs ~113 KB of translated
 * code, the colour core's block holds ~57 KB). A reserve stays free for the sound driver and the SD card (saves). */
#define XJX_RESERVE (20 * 1024)   /* (2026-12-03: 24 -> 20 KB; the game had 53 KB free, largest 23.5 KB, and got nothing) */
#define XJX_KEEP_BLOCK (8 * 1024)
static void *s_xjx[6]; static int s_xjx_n; static uint32_t s_xjx_bytes; static void *s_xjp[2];
#define XJP_USE 0   /* 2026-12-03: PSRAM pieces made the owner's session slower (108.7 vs 93 s): off */
#define XJP_BYTES (124 * 1024 + 64)   /* the translator's PSRAM pieces (2) */
static uint32_t s_xjx_reserve = XJX_RESERVE;   /* (the bench lowers it to test the pieces) */
static void t18_extra_cache(void)
{
    void t18_xjit_add_cache(void *, uint32_t), t18_xjit_add_cache_ext(void *, uint32_t);
    for (int i = 0; i < 2 && XJP_USE; i++) { if (!s_xjp[i]) s_xjp[i] = heap_caps_aligned_alloc(64, XJP_BYTES, MALLOC_CAP_SPIRAM); if (s_xjp[i]) t18_xjit_add_cache_ext(s_xjp[i], XJP_BYTES); }
    if (!s_xjx_n) {
        s_xjx_bytes = 0;
        while (s_xjx_n < 6) {
            size_t fr = heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
            size_t lb = heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
            if (fr < s_xjx_reserve + 8192) break;
            size_t take = lb; if (fr - take < s_xjx_reserve) take = fr - s_xjx_reserve;
            if (take < 8192) break;
            void *p = heap_caps_malloc(take, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
            if (!p) break;
            if (heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) < XJX_KEEP_BLOCK) {
                /* (taking the whole block left no XJX_KEEP_BLOCK piece: take less of it, the rest stays free) */
                heap_caps_free(p);
                if (take < XJX_KEEP_BLOCK + 512 + 8192) break;
                take -= XJX_KEEP_BLOCK + 512;
                p = heap_caps_malloc(take, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
                if (!p) break;
                if (heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) < XJX_KEEP_BLOCK) { heap_caps_free(p); break; }
            }
            s_xjx[s_xjx_n++] = p; s_xjx_bytes += (uint32_t)take;
        }
    }
    for (int i = 0; i < s_xjx_n; i++) t18_xjit_add_cache(s_xjx[i], (uint32_t)heap_caps_get_allocated_size(s_xjx[i]));
}
static void t18_extra_cache_free(void) { for (int i = 0; i < s_xjx_n; i++) heap_caps_free(s_xjx[i]); s_xjx_n = 0; s_xjx_bytes = 0; for (int i = 0; i < 2; i++) { heap_caps_free(s_xjp[i]); s_xjp[i] = NULL; } }

/* Only the T18 task (or its parked menu job) may change these arenas.
 * The colour emulator always owns a complete Emu. Reserve that fallback
 * BEFORE splitting its idle arena, so even an OOM exit needs no allocation. */
#define T18_FAST (MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)
#define T18_PIN_BYTES (24u * 1024)
static bool s_bt_lent, s_bt_shrunk, t18_wifi_hold;
static void *t18_pin;
extern int t18_xjit_on;
void t18_xjit_park(void), t18_xjit_free(void), t18_xjit_set_cache(void *, uint32_t);
int t18_xjit_cache_ready(void);

static void t18_cache_detach(void)
{
    t18_xjit_on=0;
    t18_xjit_park();
    t18_extra_cache_free();
}

static void t18_cache_attach(bool extra)
{
    void *block=t18_pin ? t18_pin : (void *)s_emu_buf;
    if(!block || !esp_ptr_in_diram_dram(block))return;
    t18_xjit_set_cache(block,t18_pin ? T18_PIN_BYTES : sizeof(Emu));
    if(!t18_xjit_cache_ready()){t18_xjit_free();return;}
    if(extra)t18_extra_cache();
    t18_xjit_on=1;
}

/* Grow in place or move to another internal block. On failure the old
 * block is still ours and can be extended by disjoint cache pieces. */
static void t18_cache_grow(void)
{
    if(!t18_pin)return;
    void *p=heap_caps_realloc(t18_pin,sizeof(Emu),T18_FAST);
    if(!p)return;
    heap_caps_free(s_emu_buf);
    s_emu_buf=p;
    t18_pin=NULL;
}

static bool t18_cache_start(void)
{
    t18_cache_detach();
    if(!s_emu_buf || s_emu_lent)return false;
    if(!esp_ptr_in_diram_dram(s_emu_buf)){
        t18_pin=heap_caps_malloc(T18_PIN_BYTES,T18_FAST);
        t18_cache_grow();
    }
    t18_cache_attach(false);
    return t18_xjit_on!=0;
}

bool t18_bt_shrink_memory(size_t peer_need)
{
    if(peer_need){
        t18_peer_strip(true);
        if(heap_caps_get_free_size(T18_FAST)>=peer_need)return false;
    }
    if(!t18_xjit_on || !s_xjx_n || s_bt_lent || s_bt_shrunk)return false;
    t18_cache_detach();
    s_bt_shrunk=true;
    t18_cache_attach(false);
    return true;
}

bool t18_bt_lend_memory(void)
{
    if(!t18_xjit_on || !s_emu_buf || s_emu_lent || s_bt_lent)return false;
    if(t18_pin)return t18_bt_shrink_memory(0);
    void *backup=heap_caps_calloc(1,sizeof(Emu),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if(!backup)return t18_bt_shrink_memory(0);
    t18_cache_detach();
    t18_pin=heap_caps_realloc(s_emu_buf,T18_PIN_BYTES,T18_FAST);
    if(t18_pin){
        s_emu_buf=backup;
        s_bt_lent=true;
    }else heap_caps_free(backup);
    t18_cache_attach(!t18_pin && !s_bt_shrunk);
    return s_bt_lent;
}

void t18_bt_unlend_memory(void)
{
    if(t18_wifi_hold || !(s_bt_lent || s_bt_shrunk))return;
    t18_peer_strip(false);
    t18_cache_detach();
    t18_cache_grow();
    s_bt_lent=s_bt_shrunk=false;
    t18_cache_attach(true);
}
void t18_bt_unshrink_memory(void){t18_bt_unlend_memory();}

/* Caller has already released the translator. No dependency on free heap. */
static void t18_cache_finish(void)
{
    t18_extra_cache_free();
    heap_caps_free(t18_pin);
    t18_pin=NULL;
    t18_wifi_hold=s_bt_lent=s_bt_shrunk=false;
}
