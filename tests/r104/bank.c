// SPDX-License-Identifier: GPL-3.0-or-later
// Run inside an empty temporary directory. Only synthetic DBK1-3 records.
// The S3 fixture separately exercises cartridge moves against a private ROM.
#include <stdbool.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <assert.h>
#include <errno.h>
#include <string.h>
#include <unistd.h>
#define heap_caps_malloc(n,flags) malloc(n)
#define heap_caps_free free
#define save_daily_backup(...) ((void)0)
#define ESP_LOGW(...) ((void)0)
#define DB_ROOT "fixture/"
#include "digi_store.inc"
#include "digi_catalog.inc"
#define PATH DB_ROOT "live.sav"
static DbBook b,old;
#define EQ(A,B) assert(memcmp(&(A),&(B),sizeof(A))==0)
// This test links the real persistence code with a minimal cartridge interface.
size_t dmc_bank_size(void){return 57840;}
size_t dmc_bank_size20(void){return 127472;}
size_t dmc_bank_image_size(const void *image){return *(const uint32_t *)image;}
unsigned dmc_bank_count(unsigned ed){return ed==DB_20TH?DB_20_COUNT:18;}
bool dmc_bank_valid(const DbPet *p){
    return p->edition && p->edition<=DB_EDITIONS && p->words[0]<dmc_bank_count(p->edition);
}
static void previous(unsigned masks,int journal,size_t stub){
    const char *bak=masks==18?DB_DIR "/bank-v1.bak":DB_DIR "/bank-v2.bak";remove(bak);
    unsigned size=masks==18?DB_OLD_BOOK:DB_V2_BOOK;
    unsigned n=size+(journal?sizeof(DbHeader)+stub:0);
    unsigned char *buf=calloc(1,n);
    unsigned char *disk=buf+(journal?sizeof(DbHeader):0);
    uint32_t *h=(uint32_t*)disk;h[1]=masks==18?DB_TAG_V1:DB_TAG_V2;h[2]=3;h[3]=77;
    for(unsigned u=0;u<4;u++){
        unsigned char *q=disk+16+u*(masks*8+120*sizeof(DbPet));
        unsigned ed=1+u;
        ((uint64_t*)q)[ed-1]=1ULL<<u;((uint64_t*)q)[masks-1]=0x4000;
        DbPet *p=((DbPet*)(q+8*masks))+(119-u);
        p->edition=ed;p->count=18;p->words[0]=u;p->words[2]=123+u;
    }
    h[0]=db_checksum(h,size);
    if(journal){
        DbHeader *j=(DbHeader*)buf;
        if(stub){j->size=stub;strcpy(j->save,PATH);memset(buf+n-stub,0x53,stub);}
        j->check=db_checksum(j,n);assert(db_write(DB_MOVE,buf,n));
    }else assert(db_write(DB_BOOK,buf,n));
    memset(&b,0xac,sizeof b);assert(db_load(&b));assert(db_unchanged(&b));
    if(journal){assert(access(DB_MOVE,F_OK)!=0);if(stub)assert(db_matches(PATH,buf+n-stub,stub));}
    else assert(db_matches(DB_BOOK,buf,n));
    assert(b.revision==77 && b.player==3);
    for(int i=0;i<4;i++)assert(b.users[i].slots[119-i].words[2]==123+i && b.users[i].dex[masks-1]==0x4000);
    assert(db_commit(&b,NULL,NULL)==DB_OK);assert(b.magic==DB_TAG);old=b;assert(db_load(&b));EQ(old,b);
    assert(db_matches(bak,disk,size));
    free(buf);
}
static void reset(void){remove(DB_BOOK);remove(DB_MOVE);remove(PATH);assert(db_load(&b));memset(db_known,0,sizeof db_known);}
int main(void)
{
    assert(mkdir(DB_ROOT,0700)==0);
    reset();
    for(int i=18;i<=20;i+=2){
        previous(i,0,0);
        previous(i,1,0);
        previous(i,1,dmc_bank_size());
    }
    reset();
    for(unsigned id=0;id<DB_20_COUNT;id++){
        const DbPet p={DB_20TH,20,{id}};
        assert(strcmp(db_species(DB_20TH,id)->name,"UNKNOWN"));
        db_mark(b.users+3,&p);
        b.users[3].slots[id%DB_SLOTS]=p;
    }
    uint32_t *image=calloc(1,dmc_bank_size20());
    assert(image);
    image[0]=dmc_bank_size20();
    assert(db_commit(&b,PATH,image)==DB_OK && db_matches(PATH,image,image[0]));
    free(image);
    old=b;
    assert(db_load(&b));EQ(old,b);
    for(unsigned id=0;id<DB_20_COUNT;id++){
        assert(db_found(&b.users[3],DB_20TH,id));
        assert(!db_found(&b.users[0],DB_20TH,id));
    }
    b.users[3].dex[DB_20TH+1]|=1ull<<19;
    b.check=db_digest(&b);
    assert(!db_valid(&b));
    assert(db_write(DB_MOVE,&old,sizeof old-1));
    assert(!db_recover() && db_matches(DB_BOOK,&old,sizeof old));
    puts("PASS Bank migration, archives, pending transactions, profiles and 147-entry Digidex");
}
