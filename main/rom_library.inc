// SPDX-License-Identifier: GPL-3.0-or-later
/* Both boards. Enumerate the card once per refresh. Keep the directory queue
 * and the few persistent paths in PSRAM. No recursion, open parent, or
 * renaming during readdir. The launcher still identifies saves by basename. */
#include <errno.h>
#ifndef RF_SD
#define RF_SD "/sdcard"
#endif
#define RF_ROMS RF_SD "/roms"
typedef struct RfPath { struct RfPath *next; char path[]; } RfPath;
typedef struct { RfPath *head, *last; } RfQueue;
static unsigned rf_moved, rf_conflicts, rf_errors;
static void rf_push(RfQueue *q, const char *path)
{
    size_t n = strlen(path) + 1;
    RfPath *item = heap_caps_malloc(sizeof *item + n, MALLOC_CAP_SPIRAM);
    if (!item) { rf_complete = false; return; }
    memcpy(item->path, path, n);
    item->next = NULL;
    if (q->last) q->last->next = item;
    else q->head = item;
    q->last = item;
}
static RfPath *rf_pop(RfQueue *q)
{
    RfPath *p = q->head;
    q->head = p->next;
    if (!q->head) q->last = NULL;
    return p;
}
static bool rf_reserved(const char *name)
{
    /* Never import from data managed by another feature, or from the trash. */
    static const char *const skip[] = {
        "saves", "save", "backups", "backup", "dlc", "bios", "exports",
        "screenshots", "skins", "update", "updates", "firmware", "snaps",
        "logs", "bank", "digimon bank", "system volume information", "$recycle.bin",
        "found.000", "lost.dir", "__macosx", "t18"
    };
    for (size_t i = 0; i < sizeof skip / sizeof *skip; ++i)
        if (!strcasecmp(name, skip[i])) return true;
    return false;
}
static bool rf_inside(const char *path)
{
    return !strncasecmp(path, RF_ROMS "/", sizeof RF_ROMS);
}
static bool rf_candidate(const char *name, bool inside)
{
    const char *ext = strrchr(name, '.');
    if (!ext) return true;
    if (!strcasecmp(ext, ".sav")) return inside;  /* validated exports only */
    return strcasecmp(ext, ".bak") && strcasecmp(ext, ".prev") &&
        strcasecmp(ext, ".tmp") && strcasecmp(ext, ".part") &&
        strcasecmp(ext, ".pet") && strcasecmp(ext, ".zip") && strcasecmp(ext, ".log");
}
/* Resolve duplicate save keys deterministically in favour of the library.
 * A misplaced copy must never shadow the version in an established folder. */
static unsigned rf_priority(const char *path)
{
    if (!rf_inside(path)) return 2;
    const char *dir = path + sizeof RF_ROMS;
    static const char *const groups[] = {RF_CLASSIC,RF_DIGI,RF_OTHER,RF_VPETS,RF_COLOUR,RF_CDIGI};
    for (size_t i=0; i<sizeof groups/sizeof *groups; ++i) {
        size_t n=strlen(groups[i]);
        if (!strncasecmp(dir,groups[i],n) && dir[n]=='/') return 0;
    }
    return 1;
}
static void rf_collect(RfQueue files[3])
{
    static EXT_RAM_BSS_ATTR char path[RF_PATH_MAX];
    RfQueue dirs = {0};
    rf_push(&dirs, RF_ROMS);
    if (s_rom_sort == 1) rf_push(&dirs, RF_SD);
    while (dirs.head) {
        RfPath *base = rf_pop(&dirs);
        const bool root = !strcmp(base->path, RF_SD);
        DIR *dir = opendir(base->path);
        if (!dir) { rf_complete = false; free(base); continue; }
        for (;;) {
            errno = 0;
            struct dirent *e = readdir(dir);
            if (!e) { if (errno) rf_complete = false; break; }
            const char *name = e->d_name;
            if (!name[0] || name[0] == '.' || strchr(name, '/') || strchr(name, '\\')) continue;
            int n = snprintf(path, sizeof path, "%s/%s", base->path, name);
            if (n < 0 || n >= (int)sizeof path) { rf_complete = false; continue; }
            if (e->d_type == DT_DIR) {
                if ((root && !strcasecmp(name, "roms")) || rf_reserved(name)) continue;
                rf_push(&dirs, path);
            } else if (e->d_type == DT_REG && rf_candidate(name, rf_inside(path))) {
                struct stat st;
                if (stat(path, &st)) { rf_complete = false; continue; }
                if (st.st_size == PMM_BIOS_SIZE || cls_known_size((uint32_t)st.st_size) ||
                    st.st_size == 0x400000 || (st.st_size >= 0x7f0000 && st.st_size <= 0x800000) ||
                    st.st_size == DV_BYTES || (rf_inside(path) && ends_with_ci(name, ".bin") && st.st_size >= 0x100000))
                    rf_push(&files[rf_priority(path)], path);
            }
        }
        closedir(dir);
        free(base);
    }
}
/* Some old files have a name longer than the launcher's 63-byte save key.
 * Keep their name on the SD and use a stable, short key, independent of folder.
 * A suffix is essential: save_path replaces the last extension. */
static void rf_key(char key[64], const char *file)
{
    size_t len = strlen(file);
    if (len < 64 && strrchr(file, '.') && !ends_with_ci(file, ".")) memcpy(key, file, len + 1);
    else if (len < 60 && !strchr(file, '.')) snprintf(key, 64, "%s.bin", file);
    else snprintf(key, 64, "game_%08lx_%08lx.bin",
        (unsigned long)rs_fnv((const uint8_t *)file, len),
        (unsigned long)cls_crc32((const uint8_t *)file, len));
}
static bool rf_mkdir(const char *dir)
{
    return mkdir(dir, 0777) == 0 || errno == EEXIST;
}
/* Allocate before rename, so even on a very full card a failed move keeps
 * the exact original launch path. There is no copy/delete fallback. */
static char *rf_store(const char *from, const char *folder, const char *file)
{
    static EXT_RAM_BSS_ATTR char to[RF_PATH_MAX];
    char dir[64];
    bool move = false;
    if (s_rom_sort == 1 && folder) {
        int d = snprintf(dir, sizeof dir, RF_ROMS "/%s", folder);
        int n = snprintf(to, sizeof to, "%s/%s", dir, file);
        if (n < 0 || d < 0 || n >= (int)sizeof to || d >= (int)sizeof dir) rf_complete = false;
        else if (strcasecmp(from, to)) {
            char *slash = strrchr(dir, '/');
            *slash = 0;
            bool ok = rf_mkdir(dir);
            *slash = '/';
            struct stat st;
            if (!ok || !rf_mkdir(dir)) ++rf_errors;
            else if (stat(to, &st) == 0) {
                ++rf_conflicts;
                ESP_LOGW(TAG, "ROM already present at %s, leaving %s unchanged", to, from);
                return NULL; /* prefer the one already at its destination */
            } else if (errno == ENOENT) move = true;
            else ++rf_errors;
        }
    }
    size_t bytes = strlen(from) + 1;
    if (move && strlen(to) + 1 > bytes) bytes = strlen(to) + 1;
    char *path = heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM);
    if (!path) { rf_complete = false; return NULL; }
    if (move) {
        if (rename(from, to) == 0) { ++rf_moved; from = to; }
        else { ++rf_errors; ESP_LOGW(TAG, "ROM move failed, using %s", from); }
    }
    strcpy(path, from);
    return path;
}
/* Keys are shared by the ROM cache, save slots, the Bank, and thumbnails.
 * Two different extensions with the same stem must never share a save. */
static bool rf_same_save(const char *a, const char *b)
{
    const char *ad = strrchr(a, '.'), *bd = strrchr(b, '.');
    return ad && bd && ad-a == bd-b && !strncasecmp(a,b,(size_t)(ad-a));
}
static bool rf_taken(const char *key)
{
    for (int i=0;i<s_rom_count;++i) if (rf_same_save(key,s_rom_file[i])) return true;
    for (int i=0;i<s_cls_cache_n;++i) if (rf_same_save(key,s_cls_cache[i].file)) return true;
    return false;
}
static bool rf_target(const char *path, const char *folder)
{
    if (!folder || !rf_inside(path)) return false;
    const char *s = path + sizeof RF_ROMS;
    const char *end = strrchr(s, '/');
    return end && (size_t)(end-s)==strlen(folder) && !strncasecmp(s,folder,(size_t)(end-s));
}
static void rf_colour(const char *path, const char *file, const char *key, const struct stat *st)
{
    if (ends_with_ci(file,".sav") && !rom_image_file(path)) return;
    RomInfo ri;
    bool cached = rom_identify_at(key, path, &ri, false);
    const char *fd = ri.known ? rf_folder(ri.m) : NULL;
    /* A cache hit by size and timestamp is fine for listing. Require a
     * current content check for every move, including a reused path. */
    if (fd && s_rom_sort==1 && !rf_target(path,fd) && cached) {
        rom_identify_at(key, path, &ri, true);
        fd = ri.known ? rf_folder(ri.m) : NULL;
    }
    if (st->st_size != 0x400000 && st->st_size != DV_BYTES &&
        (st->st_size<0x7f0000 || st->st_size>0x800000)) fd = NULL;
    if (!fd && (!rf_inside(path) || !ends_with_ci(file, ".bin"))) return;
    if (s_rom_count >= MAX_ROMS) { rf_complete=false; return; }
    char *stored = rf_store(path,fd,file);
    if (!stored) return;
    if (strcmp(path,stored)) {
        uint32_t old = rs_fnv((const uint8_t *)path,strlen(path));
        for (int i=0;i<s_ridx_n;i++) if (s_ridx[i].key==old) {
            s_ridx[i].key=rs_fnv((const uint8_t *)stored,strlen(stored));
            s_ridx_dirty=true;
            break;
        }
    }
    strcpy(s_rom_file[s_rom_count],key);
    s_rom_abs[s_rom_count++]=stored;
    strcpy(s_ri_file[s_ri_n],key);
    s_ri[s_ri_n++]=ri;
}
static void rf_classic(const char *path, const char *file, const char *key,
                       const struct stat *st, int *reads)
{
    static EXT_RAM_BSS_ATTR uint8_t buf[16384];
    if (ends_with_ci(file,".sav")) return;
    uint32_t size=(uint32_t)st->st_size;
    const bool bios=size==PMM_BIOS_SIZE;
    if (!bios && !cls_known_size(size)) return;
    uint32_t id=cls_fnv_add(0x811c9dc5u,path,strlen(path));
    uint32_t crc=0,fnv=0x811c9dc5u;
    int like=-1;
    const bool cached = cls_idx_get(id,st,&crc,&fnv,&like);
    const ClsInfo *exact=cached ? cls_identify(crc,size) : NULL;
    const char *cached_dir=exact ? RF_CLS_DIR[cls_group(exact)] : NULL;
    if (!cached || (s_rom_sort==1 && !rf_target(path,bios?RF_OTHER:cached_dir))) {
        FILE *f=fopen(path,"rb");
        if (!f) { rf_complete=false; return; }
        *reads += 1;
        size_t got=0, k;
        crc=0; fnv=0x811c9dc5u; like=-1;
        while ((k=fread(buf,1,sizeof buf,f))>0) {
            crc=cls_crc32_add(crc,buf,k); fnv=cls_fnv_add(fnv,buf,k); got+=k;
        }
        bool ok=!ferror(f) && got==size;
        fclose(f);
        if (!ok) { rf_complete=false; return; }
        exact=cls_identify(crc,size);
        if (!bios && !exact && size<=sizeof buf) like=cls_like_known(buf,size);
        if (rf_inside(path) || exact || like>=0) cls_idx_put(id,st,crc,fnv,like);
    }
    if (bios) {
        if (crc==PMM_BIOS_CRC && !s_pm_bios_path[0] && rf_inside(path)) {
            char *saved=rf_store(path,RF_OTHER,file);
            if (saved) { strcpy(s_pm_bios_path,saved); free(saved); }
        }
        return;
    }
    /* A filename-only mod or size-only homebrew guess can be played from
     * roms/, but can never authorize moving a file. */
    if (!exact && like<0 && (!rf_inside(path) ||
        !(ends_with_ci(file,".bin") || ends_with_ci(file,".min") || ends_with_ci(file,".tnx")))) return;
    const ClsInfo *ci=cls_identify_file(key,crc,fnv,size,like);
    if (!ci) return;
    if (s_cls_cache_n >= RF_CLASSIC_MAX) { rf_complete=false; return; }
    char *saved=rf_store(path,(exact || like>=0) ? RF_CLS_DIR[cls_group(ci)] : NULL,file);
    if (!saved) return;
    if (strcmp(saved,path)) cls_idx_put(cls_fnv_add(0x811c9dc5u,saved,strlen(saved)),st,crc,fnv,like);
    for (int i=0;i<s_cls_cache_n;i++) {
        if (s_cls_cache[i].ci->crc==crc && s_cls_cache[i].fnv==fnv) {free(saved);return;}
    }
    ClsRom *r=&s_cls_cache[s_cls_cache_n++];
    strcpy(r->file,key);
    r->path=saved; r->ci=ci; r->fnv=fnv; r->order=like>=0?like:0;
    for (int i=cls_known_count()-1;i>=0;i--)
        if (cls_known(i)->crc==ci->crc || (cls_is_mod(ci) && cls_dm_version(ci)>=0 &&
                cls_dm_version(cls_known(i))==cls_dm_version(ci))) r->order=i;
}
static void rf_scan(void)
{
    for (int i=0;i<s_rom_count;++i) free(s_rom_abs[i]);
    for (int i=0;i<s_cls_cache_n;++i) free(s_cls_cache[i].path);
    s_rom_count=s_ri_n=s_cls_cache_n=0;
    s_pm_bios_path[0]=0;
    cls_mod_reset();
    cls_idx_load();
    rf_complete=true;
    rf_moved=rf_conflicts=rf_errors=0;
    RfQueue files[3]={0};
    rf_collect(files);
    int reads=0;
    for (int group=0;group<3;group++) while (files[group].head) {
        RfPath *p=rf_pop(&files[group]);
        const char *path=p->path;
        const char *file=strrchr(path,'/')+1;
        struct stat st;
        char key[64];
        rf_key(key,file);
        if (stat(path,&st)!=0 || !S_ISREG(st.st_mode)) rf_complete=false;
        else if (rf_taken(key)) {
            ++rf_conflicts;
            ESP_LOGW(TAG,"Duplicate save key: %s remains in place",path);
        } else if (st.st_size==PMM_BIOS_SIZE || cls_known_size((uint32_t)st.st_size))
            rf_classic(path,file,key,&st,&reads);
        else rf_colour(path,file,key,&st);
        free(p);
    }
    ESP_LOGI(TAG,"SD: moved %u, conflicts %u, failed %u, classic reads %d, complete %d",
             rf_moved,rf_conflicts,rf_errors,reads,rf_complete);
    cls_finish(s_cls_cache,s_cls_cache_n);
}
