/* SPDX-License-Identifier: GPL-3.0-or-later
 * Digimon Bank storage. All calls are made by the UI with the guest paused.
 * The book never contains a complete save. A short-lived write-ahead journal
 * holds both post-images until FAT has installed and verified them.
 */
#include "dmc_bank.h"
#ifndef DB_ROOT
#define DB_ROOT "/sdcard/saves/"
#endif
#define DB_DIR DB_ROOT "digibank"
#define DB_BOOK DB_DIR "/bank.dat"
#define DB_TEMP DB_DIR "/move.new"
#define DB_MOVE DB_DIR "/move.txn"
#define DB_TAG_V1 0x314b4244u
#define DB_TAG 0x324b4244u
enum { DB_USERS=4, DB_SLOTS=120 };
typedef struct {
    uint64_t dex[DB_EDITIONS];
    DbPet slots[DB_SLOTS];
} DbUser;
typedef struct {
    uint32_t check, magic, player, revision;
    DbUser users[DB_USERS];
} DbBook;
typedef struct {
    uint32_t check, size;
    char save[160];
} DbHeader;
typedef struct {
    DbHeader head;
    DbBook book;
} DbJournal;
/* DBK1 (R04-R06) has 18 Dex masks and 120 slots per player. DBK2 appends
 * two masks before the slots. Slot bytes, edition IDs and art paths are stable. */
enum { DB_OLD_DEX=18, DB_OLD_USER=5904, DB_OLD_BOOK=23632 };
_Static_assert(sizeof(DbPet)==48 && DB_OLD_USER==DB_OLD_DEX*8+DB_SLOTS*sizeof(DbPet) &&
               DB_OLD_BOOK==16+DB_USERS*DB_OLD_USER,"Bank legacy layout");
_Static_assert(sizeof(DbHeader)==168 && sizeof(DbBook)==23696 &&
               sizeof(DbJournal)==sizeof(DbHeader)+sizeof(DbBook),"Bank disk layout");
typedef struct {
    uint32_t check;
    DbArt art;
} DbPortrait;
typedef enum { DB_OK, DB_IO, DB_PENDING, DB_REFUSED } DbResult;
typedef enum { DB_PUT, DB_TAKE, DB_DELETE, DB_SWAP } DbAction;

static uint32_t db_continue(uint32_t h,const void *data,size_t size)
{
    const uint8_t *p=data;
    for(size_t i=0;i<size;i++)h=(h^p[i])*16777619u;
    return h;
}
static uint32_t db_hash(const void *data,size_t size)
{
    return db_continue(2166136261u,data,size);
}
static uint32_t db_checksum(const void *data,size_t size)
{
    return db_hash((const uint8_t *)data+4,size-4);
}
static void *db_alloc(size_t size)
{
    return heap_caps_malloc(size,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
}
static bool db_path_ok(const char *path)
{
    size_t pre=sizeof(DB_ROOT)-1, n=strnlen(path,160);
    return n>pre+4 && n<160 && !strncmp(path,DB_ROOT,pre) &&
        !strcmp(path+n-4,".sav") && !strpbrk(path+pre,"/\\:");
}
/* Retain the original magic and checksum in memory until an actual commit.
 * A read-only visit never rewrites bank.dat. The card-change check still
 * compares the exact original file, even when the user edits a slot. */
static uint32_t db_digest(const DbBook *b)
{
    if(b->magic!=DB_TAG_V1)return db_checksum(b,sizeof *b);
    uint32_t h=db_checksum(b,16);
    for(unsigned u=0;u<DB_USERS;u++){
        const DbUser *p=&b->users[u];
        h=db_continue(h,p->dex,DB_OLD_DEX*sizeof(uint64_t));
        h=db_continue(h,p->slots,sizeof p->slots);
    }
    return h;
}
static bool db_valid(const DbBook *b)
{
    if((b->magic!=DB_TAG && b->magic!=DB_TAG_V1) || b->player>=DB_USERS ||
       b->check!=db_digest(b))return false;
    for(unsigned u=0;u<DB_USERS;u++){
        const DbUser *p=&b->users[u];
        for(unsigned e=0;e<DB_EDITIONS;e++)
            if((b->magic==DB_TAG_V1 && e>=DB_OLD_DEX && p->dex[e]) ||
               (p->dex[e]>>dmc_bank_count(e+1)))return false;
        for(unsigned i=0;i<DB_SLOTS;i++){
            const DbPet *v=&p->slots[i];
            if(v->edition && (!dmc_bank_valid(v) ||
               !(p->dex[v->edition-1]&(UINT64_C(1)<<v->words[0]))))return false;
        }
    }
    return true;
}
static bool db_decode(DbBook *b,size_t bytes)
{
    if(bytes==DB_OLD_BOOK && b->magic==DB_TAG_V1){
        /* Expand backwards in the original allocation. Move slots first:
         * for player 1 their source overlaps the two new masks. */
        const size_t masks=DB_OLD_DEX*sizeof(uint64_t);
        for(int u=DB_USERS-1;u>=0;u--){
            DbUser *p=&b->users[u];
            uint8_t *old=(uint8_t *)b+16+(size_t)u*DB_OLD_USER;
            memmove(p->slots,old+masks,sizeof p->slots);
            memmove(p->dex,old,masks);
            memset(p->dex+DB_OLD_DEX,0,sizeof p->dex-masks);
        }
    }else if(bytes!=sizeof *b || b->magic!=DB_TAG)return false;
    return db_valid(b);
}
static bool db_read(const char *path,void *out,size_t size)
{
    FILE *f=fopen(path,"rb");
    if(!f)return false;
    bool ok=fread(out,1,size,f)==size && fgetc(f)==EOF && !ferror(f);
    return fclose(f)==0 && ok;
}
static bool db_compare(FILE *f,const void *data,size_t size)
{
    uint8_t part[512];
    const uint8_t *p=data;
    bool ok=true;
    while(size && ok){
        size_t n=size>sizeof part ? sizeof part : size;
        ok=fread(part,1,n,f)==n && !memcmp(part,p,n);
        size-=n;p+=n;
    }
    return ok;
}
static bool db_matches(const char *path,const void *data,size_t size)
{
    FILE *f=fopen(path,"rb");
    if(!f)return false;
    bool ok=db_compare(f,data,size) && fgetc(f)==EOF && !ferror(f);
    return fclose(f)==0 && ok;
}
static bool db_write(const char *path,const void *data,size_t size)
{
    FILE *f=fopen(path,"wb");
    if(!f)return false;
    bool ok=fwrite(data,1,size,f)==size && !fflush(f);
    if(fclose(f)!=0)ok=false;
    return ok && db_matches(path,data,size);
}
static bool db_stage(char *tmp,size_t cap,const char *path,const void *data,size_t size)
{
    int len=snprintf(tmp,cap,"%s.dbn",path);
    return len>0 && (size_t)len<cap &&
        (db_matches(tmp,data,size) || db_write(tmp,data,size));
}
static bool db_install(const char *path,const char *tmp,const void *data,size_t size)
{
    if(rename(tmp,path)!=0){
        if(errno!=EEXIST || remove(path)!=0 || rename(tmp,path)!=0)return false;
    }
    return db_matches(path,data,size);
}
static bool db_replace(const char *path,const void *data,size_t size)
{
    char tmp[176];
    if(db_matches(path,data,size))return true;
    return db_stage(tmp,sizeof tmp,path,data,size) && db_install(path,tmp,data,size);
}
static bool db_apply_files(const DbJournal *j)
{
    if(j->head.size && !db_replace(j->head.save,j+1,j->head.size))return false;
    if(!db_replace(DB_BOOK,&j->book,sizeof j->book))return false;
    return remove(DB_MOVE)==0;
}
/* Idempotent replay before dmc_resume and before opening any book. Do not
 * start or autosave a game over a pending transaction if replay cannot finish. */
static bool db_recover(void)
{
    struct stat st;
    if(stat(DB_MOVE,&st)!=0)return errno==ENOENT;
    const size_t size=(size_t)st.st_size;
    const size_t legacy=sizeof(DbHeader)+DB_OLD_BOOK;
    const bool v1=size==legacy || size==legacy+dmc_bank_size();
    const size_t prefix=v1 ? legacy : sizeof(DbJournal);
    if(size!=prefix && size!=prefix+dmc_bank_size())return false;
    DbJournal *j=db_alloc(sizeof *j+(size-prefix));
    if(!j)return false;
    bool ok=db_read(DB_MOVE,j,size) && j->head.check==db_checksum(j,size) &&
        j->head.size==size-prefix && (!j->head.size || db_path_ok(j->head.save));
    if(ok){
        if(v1 && j->head.size)memmove(j+1,(uint8_t *)j+prefix,j->head.size);
        ok=db_decode(&j->book,prefix-sizeof(DbHeader));
        if(ok && v1){
            j->book.magic=DB_TAG;
            j->book.check=db_checksum(&j->book,sizeof j->book);
        }
        if(ok)ok=db_apply_files(j);
    }
    heap_caps_free(j);
    return ok;
}
static bool db_load(DbBook *b)
{
    if(!db_recover())return false;
    struct stat st;
    if(stat(DB_BOOK,&st)==0){
        size_t bytes=(size_t)st.st_size;
        return (bytes==DB_OLD_BOOK || bytes==sizeof *b) &&
            db_read(DB_BOOK,b,bytes) && db_decode(b,bytes);
    }
    if(errno!=ENOENT || (mkdir(DB_DIR,0777)!=0 && errno!=EEXIST))return false;
    memset(b,0,sizeof *b);
    b->magic=DB_TAG;b->check=db_checksum(b,sizeof *b);
    return true;
}
static bool db_unchanged(const DbBook *b)
{
    /* The player may have removed or changed the card while viewing the grid. */
    struct stat st;
    if(stat(DB_BOOK,&st)!=0)return errno==ENOENT && !b->revision;
    FILE *f=fopen(DB_BOOK,"rb");
    if(!f)return false;
    uint8_t buf[512];
    uint32_t hdr[4];
    bool ok=fread(hdr,1,sizeof hdr,f)==sizeof hdr && hdr[0]==b->check &&
            hdr[1]==b->magic && hdr[3]==b->revision;
    uint32_t h=ok ? db_checksum(hdr,sizeof hdr) : 0;
    const size_t bytes=b->magic==DB_TAG_V1 ? DB_OLD_BOOK : sizeof *b;
    for(size_t left=bytes-sizeof hdr;ok && left;){
        size_t n=left<sizeof buf ? left : sizeof buf;
        ok=fread(buf,1,n,f)==n;
        if(ok)h=db_continue(h,buf,n);
        left-=n;
    }
    ok=ok && h==b->check && fgetc(f)==EOF && !ferror(f);
    return fclose(f)==0 && ok;
}
static bool db_journal_io(const char *path,bool write,const DbHeader *h,
                          const DbBook *book,const void *image)
{
    FILE *f=fopen(path,write?"wb":"rb");
    if(!f)return false;
    bool ok;
    if(write){
        ok=fwrite(h,1,sizeof *h,f)==sizeof *h && fwrite(book,1,sizeof *book,f)==sizeof *book &&
           (!h->size || fwrite(image,1,h->size,f)==h->size) && !fflush(f);
    }else{
        ok=db_compare(f,h,sizeof *h) && db_compare(f,book,sizeof *book) &&
           (!h->size || db_compare(f,image,h->size)) && fgetc(f)==EOF && !ferror(f);
    }
    return fclose(f)==0 && ok;
}
/* A failed call invalidates the caller's edited copy. Reload before using
 * any slots again. DB_PENDING means the verified journal is authoritative. */
static DbResult db_commit(DbBook *b,const char *save,const void *image)
{
    if(image && (!save || !db_path_ok(save)))return DB_REFUSED;
    if(!db_unchanged(b))return DB_IO;
    b->magic=DB_TAG;
    b->revision++;
    b->check=db_checksum(b,sizeof *b);
    DbHeader head={0};
    if(image){
        memcpy(head.save,save,strlen(save)+1);
        head.size=(uint32_t)dmc_bank_size();
    }
    head.check=db_continue(db_checksum(&head,sizeof head),b,sizeof *b);
    if(image)head.check=db_continue(head.check,image,head.size);
    struct stat st;
    char stage[176];
    DbResult result=DB_IO;
    if(stat(DB_MOVE,&st)==0 || errno!=ENOENT)result=DB_PENDING;
    /* Allocate the space for both files before committing. A full card
     * must not strand a transaction that would need more space to replay. */
    else if(db_valid(b) && db_stage(stage,sizeof stage,DB_BOOK,b,sizeof *b) &&
            (!image || db_stage(stage,sizeof stage,save,image,head.size)) &&
            db_journal_io(DB_TEMP,true,&head,b,image) && db_journal_io(DB_TEMP,false,&head,b,image)){
        if(rename(DB_TEMP,DB_MOVE)==0){
            result=DB_PENDING;
            if(db_journal_io(DB_MOVE,false,&head,b,image)){
                /* The daily backup moves the old save. Only do this after the
                 * complete replacement and bank are recoverable together. */
                if(image)save_daily_backup(s_game_file,save);
                if((!image || db_install(save,stage,image,head.size)) &&
                   db_install(DB_BOOK,DB_BOOK ".dbn",b,sizeof *b) && !remove(DB_MOVE))result=DB_OK;
            }
        } else if(stat(DB_MOVE,&st)==0 || errno!=ENOENT)result=DB_PENDING;
    }
    if(result==DB_IO){
        remove(DB_TEMP);
        remove(DB_BOOK ".dbn");
        if(image){snprintf(stage,sizeof stage,"%s.dbn",save);remove(stage);}
    }
    return result;
}
static bool db_picture(DbPortrait *pic,Dmc *d,unsigned current,unsigned ed,unsigned id,bool cache)
{
    if(id>=dmc_bank_count(ed))return false;
    char path[96];
    snprintf(path,sizeof path,DB_DIR "/e%02u_%02u.pic",ed,id);
    if(db_read(path,pic,sizeof *pic) && pic->check==db_hash(&pic->art,sizeof pic->art))return true;
    if(ed!=current || !dmc_bank_art(d,id,&pic->art))return false;
    pic->check=db_hash(&pic->art,sizeof pic->art);
    return !cache || db_replace(path,pic,sizeof *pic);
}
static DbResult db_move(DbBook *book,Dmc *d,const char *save,unsigned index,
                        DbAction action,const DbPet *shown,const DbPet *backup,DbPortrait *scratch)
{
    if(index>=DB_SLOTS || !db_valid(book) || !dmc_bank_valid(shown))return DB_REFUSED;
    DbUser *u=book->users+book->player;
    DbPet *slot=u->slots+index;
    if(action==DB_PUT ? slot->edition!=0 : memcmp(slot,shown,sizeof *shown)!=0)return DB_REFUSED;
    if(action==DB_DELETE){
        memset(slot,0,sizeof *slot);
        return db_commit(book,NULL,NULL);
    }
    if(action!=DB_PUT && action!=DB_TAKE && action!=DB_SWAP)return DB_REFUSED;
    const void *image=action==DB_SWAP ? dmc_bank_prepare_swap(d,backup,shown) :
                                       dmc_bank_prepare(d,shown,action==DB_TAKE);
    if(!image)return DB_REFUSED;
    if(!db_picture(scratch,d,shown->edition,shown->edition,shown->words[0],true))return DB_IO;
    if(action==DB_SWAP && !db_picture(scratch,d,backup->edition,backup->edition,backup->words[0],true))return DB_IO;
    u->dex[shown->edition-1]|=UINT64_C(1)<<shown->words[0];
    if(action==DB_SWAP){
        u->dex[backup->edition-1]|=UINT64_C(1)<<backup->words[0];
        *slot=*backup;
    }else if(action==DB_PUT)*slot=*shown;
    else memset(slot,0,sizeof *slot);
    DbResult r=db_commit(book,save,image);
    if(r==DB_OK && !dmc_bank_apply(d,image))return DB_PENDING;
    return r;
}

/* Harvest stable home poses at existing checkpoint boundaries. No timers, SD
 * access or artwork decoding on the emulation worker. Album import is explicit
 * so switching players cannot copy another player's history. */
static uint64_t db_known;
static DbResult db_track(Dmc *d,DbBook *book,DbPortrait *tmp,DbInfo info,uint64_t earned)
{
    unsigned ed=info.backup.edition;
    DbUser *u=&book->users[book->player];
    uint64_t *mask=&u->dex[ed-1], added=earned & ~*mask;
    if(added){
        for(unsigned i=0;i<dmc_bank_count(ed);i++){
            if((added&(UINT64_C(1)<<i)) && !db_picture(tmp,d,ed,ed,i,true))return DB_IO;
        }
        *mask|=added;
        DbResult r=db_commit(book,NULL,NULL);
        if(r!=DB_OK)return r;
    }
    db_known=*mask;
    dmc_bank_ack(d);
    return DB_OK;
}
static void db_checkpoint(Dmc *d)
{
    if(!(dmc_bank_seen(d)&~db_known))return;
    DbBook *book=db_alloc(sizeof *book);
    DbPortrait *tmp=db_alloc(sizeof *tmp);
    if(book && tmp && db_load(book)){
        DbInfo info=dmc_bank_info(d);
        if(info.readable && db_track(d,book,tmp,info,info.observed)!=DB_OK)
            ESP_LOGW(TAG,"Digidex update deferred");
    }
    heap_caps_free(tmp);
    heap_caps_free(book);
}
