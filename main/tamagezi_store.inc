// SPDX-License-Identifier: GPL-3.0-or-later
/* One file per opened ROM name. Only guest data belongs in a checkpoint.
 * Keep the previous verified generation if power fails during a write. */
typedef struct {
    uint32_t magic, version, bytes, cartridge, crc;
} TgzHeader;

static TgzHeader tgz_header(const TgzState *s)
{
    return (TgzHeader){ 0x315a4754u, 1, sizeof *s, TGZ_ROM_CRC, cls_crc32(s,sizeof *s) };
}

static bool tgz_verify(const char *path,TgzState *s)
{
    FILE *f = fopen(path,"rb");
    if (!f) return false;
    TgzHeader h;
    bool ok = fread(&h,1,sizeof h,f)==sizeof h && fread(s,1,sizeof *s,f)==sizeof *s &&
              fgetc(f)==EOF && !ferror(f);
    if (fclose(f) || !ok || !tgz_state_valid(s)) return false;
    TgzHeader expected = tgz_header(s);
    return !memcmp(&expected,&h,sizeof h);
}

static bool tgz_restore(const char *file,Tgz *m)
{
    static const char *const ext[] = { ".tgz.sav", ".tgz.new", ".tgz.bak" };
    bool found = false;
    for (unsigned i=0;i<3;i++) {
        char path[160];
        save_path(path,sizeof path,file,ext[i]);
        struct stat st;
        if (stat(path,&st)!=0) {
            if (errno!=ENOENT) return false;
            continue;
        }
        found = true;
        if (tgz_verify(path,&m->s)) {
            if (i) ESP_LOGW(TAG,"[TAMAGEZI] recovered %s",path);
            /* Reopening a sleeping game is a wake, not a second B press. */
            if (m->s.wait) m->s.press = 1;
            return true;
        }
    }
    return !found;
}

static bool tgz_save(const char *file,Tgz *m,TgzState *scratch)
{
    if (m->fault || !tgz_state_valid(&m->s)) return false;
    char path[160], tmp[160], bak[160];
    save_path(path,sizeof path,file,".tgz.sav");
    save_path(tmp,sizeof tmp,file,".tgz.new");
    save_path(bak,sizeof bak,file,".tgz.bak");
    struct stat st;
    bool exists = !stat(path,&st);
    if (!exists && errno != ENOENT) return false;
    bool good = exists && tgz_verify(path,scratch);
    /* A .new may itself be the only surviving copy after a power cut. */
    if (!good && tgz_verify(tmp,scratch)) {
        if (exists && remove(path)) return false;
        if (rename(tmp,path)) return false;
        exists = good = true;
    }
    FILE *f = fopen(tmp,"wb");
    if (!f) return false;
    TgzHeader h = tgz_header(&m->s);
    bool ok = fwrite(&h,1,sizeof h,f)==sizeof h && fwrite(&m->s,1,sizeof m->s,f)==sizeof m->s;
    if (fclose(f) || !ok || !tgz_verify(tmp,scratch) ||
        memcmp(&m->s,scratch,sizeof m->s)) return false;
    if (good) {
        if (remove(bak) && errno!=ENOENT) return false;
        if (rename(path,bak)) return false;
    } else if (exists && remove(path)) return false;
    if (!rename(tmp,path)) return true;
    if (good) (void)rename(bak,path);
    return false;
}

/* Called only with the worker parked. A failed or absent portrait must
 * leave the last valid .pet alone. The launcher invalidates its cache
 * on return from game_start. */
static uint8_t tgz_saved_group;

static void tgz_thumbnail(const char *file,Tgz *m)
{
    if (m->s.ram[0x49f]==tgz_saved_group || !tgz_has_pet(m)) return;
    PetPic *p=heap_caps_malloc(sizeof *p,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if (!p) return;
    if (tgz_pet(m,p->px,PET_KEY,&p->w,&p->h)) {
        char path[160],tmp[168],old[168];
        save_path(path,sizeof path,file,".pet");
        snprintf(tmp,sizeof tmp,"%s.tmp",path);
        snprintf(old,sizeof old,"%s.old",path);
        p->magic=PET_MAGIC;
        p->x=p->y=0;
        size_t bytes=8u+2u*p->w*p->h;
        FILE *f=fopen(tmp,"wb");
        if (f) {
            bool ok=fwrite(p,1,bytes,f)==bytes;
            if (fclose(f)) ok=false;
            if (ok && rename(tmp,path)) {
                ok=false;
                if (errno==EEXIST) {
                    remove(old);
                    if (!rename(path,old)) {
                        if (rename(tmp,path)) rename(old,path);
                        else { ok=true; remove(old); }
                    }
                }
            }
            if (ok) tgz_saved_group=m->s.ram[0x49f];
            else remove(tmp);
        }
    }
    free(p);
}

static bool tgz_export(const char *file,Tgz *m,TgzState *scratch)
{
    if (m->fault || !tgz_state_valid(&m->s)) return false;
    char stem[64],path[160];
    snprintf(stem,sizeof stem,"%s",file);
    char *dot=strrchr(stem,'.');
    if (dot) *dot=0;
    mkdir("/sdcard/exports",0777);
    uint32_t stamp;
    if (!shared_time(&stamp)) stamp=(uint32_t)(esp_timer_get_time()/1000000);
    for (int i=0;i<100;i++) {
        snprintf(path,sizeof path,"/sdcard/exports/%s_%lu_%02d.tgz.sav",stem,(unsigned long)stamp,i);
        struct stat st;
        if (!stat(path,&st)) continue;
        if (errno!=ENOENT) return false;
        FILE *f=fopen(path,"wb");
        if (!f) return false;
        TgzHeader h=tgz_header(&m->s);
        bool ok=fwrite(&h,1,sizeof h,f)==sizeof h && fwrite(&m->s,1,sizeof m->s,f)==sizeof m->s;
        if (fclose(f) || !ok || !tgz_verify(path,scratch)) { remove(path); return false; }
        return true;
    }
    return false;
}
