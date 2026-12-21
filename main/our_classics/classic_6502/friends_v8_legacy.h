/* Friends V8 through DigiNOW2.3 indexed the player by name[1..7] and
 * character. Import only proven virtual links from a restored native save.
 * UI task, before emulation starts. Old files are read-only. */
#ifndef TN_FV8_LEGACY_H
#define TN_FV8_LEGACY_H
#include "friends_v8_peer_disk.h"

static inline bool fv8_import_peer(const char *dir,const fv8_id *old,const fv8_id *profile,
                                   const fv8_id *id,const fp_state *pending){
    FV8_DISK_TMP fp_disk dst,src;
    if(!fp_disk_open(&dst,dir,profile,id))return false;
    if(dst.slot>=0)return true; /* existing state or retry after power loss */
    if(!fp_disk_open(&src,dir,old,id))return false;
    if(pending&&fv8_equal(&pending->peer,id)){
        if(src.state.seq!=UINT32_MAX&&pending->seq==src.state.seq+1)src.state=*pending;
        else if(!fp_same(&src.state,pending))return false;
    }else if(src.slot<0)return true; /* untouched stock is derived from the peer ID */
    src.state.profile=*profile;
    src.state.seq=dst.state.seq+1;
    return fp_disk_commit(dir,&src.state);
}

static inline bool fv8_import_legacy(fs_disk *dst,const char *dir,const fv8_list *native,
                                     uint32_t native_seq,uint32_t native_crc){
    if(!dst||!dir||!native||native->count>FV8_MAX)return false;
    if(dst->slot>=0||!native->count)return true;
    const fv8_id *profile=&dst->journal.meta.profile;
    fv8_id old=*profile;
    memcpy(old.name,profile->name+1,7);
    FV8_DISK_TMP fs_disk src;
    FV8_DISK_TMP fs_journal checked,merged;
    FV8_DISK_TMP fp_state proposal;
    merged=dst->journal;
    /* Larger character values could never pass the old name validator. */
    for(unsigned ch=1;ch<=26;ch++){
        old.name[7]=(uint8_t)ch;
        if(!fv8_identity_valid(&old)||fv8_equal(profile,&old))continue;
        if(!fs_disk_open(&src,dir,&old)||src.slot<0)continue;
        if(!fs_journal_reconcile(&checked,&src.journal,native)||!checked.meta.count)continue;
        /* A staged transfer is only evidence for this exact saved checkpoint. */
        char path[FS_PATH_CAP];uint32_t seq,crc;
        if(!fp_path(path,dir,&old,NULL,0))return false;
        int result=fp_read_pending(path,&old,&proposal,&seq,&crc);
        if(result<0)return false;
        const fp_state *pending=result==1&&seq==native_seq&&crc==native_crc?&proposal:NULL;
        for(unsigned j=0;j<checked.meta.count;j++){
            const fv8_id *id=&checked.meta.virtual_id[j];
            if(!memcmp(id->id,profile->id,2)||fv8_meta_find(&merged.meta,id)>=0)continue;
            if(merged.meta.count>=FV8_MAX||!fv8_import_peer(dir,&old,profile,id,pending))return false;
            merged.meta.virtual_id[merged.meta.count++]=*id;
        }
    }
    /* Publish the index last. Never write the ROM, EEPROM or native roster. */
    if(!merged.meta.count)return true;
    merged.sequence++;
    return fs_disk_commit(dst,dir,&merged);
}
#endif
