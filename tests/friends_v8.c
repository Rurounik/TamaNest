/* Synthetic Friends fixtures. Run in the test's temporary directory. */
#include <assert.h>
#include <sys/stat.h>
#include "t7_internal.h"
#include "tn_t7_port.h"
#include "friends_v8_local_api.h"
#include "friends_v8_legacy.h"
#include "friends_v8_selector.h"

extern bool vintage_tn_friends_local_rf_entry(uint16_t pc);
extern void vintage_tn_friends_bump_reset(void);
static const fv8_id player={{17,19},{2,3,4,5,6,7,8,9}};
static const fv8_id alice={{11,12},{0,11,8,2,4,26,26,26}};
static const fv8_id bob={{13,14},{1,14,1,26,26,26,26,26}};
static const fv8_id real={{15,16},{3,4,5,26,26,26,26,26}};

static void profiles(void){
    static uint8_t blank[786432];
    blank[0x7ffd]=0xc0; /* identify Friends without a game image */
    vintage_tn_t7_bind(blank,sizeof blank);
    assert(vintage_t7_init()&&vintage_t7_is_friends());
    uint8_t *w=vintage_g_wram;
    w[0x300]=player.id[0]|0x80;w[0x301]=player.id[1]|0x40;
    fv8_list list;fv8_id actual,expected=player;
    for(unsigned n=1;n<=8;n++){
        memcpy(expected.name,player.name,8);
        memset(expected.name+n,26,8-n);
        memcpy(w+0x308,expected.name,8);
        for(unsigned ch=1;ch<=38;ch++){
            w[0x310]=ch;
            assert(vintage_tn_friends_local_roster(&list,&actual));
            assert(!list.count&&fv8_equal(&actual,&expected));
        }
    }
    memset(w+0x308,26,8);
    assert(!vintage_tn_friends_local_roster(&list,&actual));
    memcpy(w+0x308,player.name,8);w[0x308]=27;
    assert(!vintage_tn_friends_local_roster(&list,&actual));
    memcpy(w+0x308,player.name,8);w[0x310]=32;
    /* A3.7 clear after Give. No interception in the editor, other PC or bank. */
    vintage_tn_friends_bump_reset();vintage_tn_friends_local_gate_enable(true);
    w[0x22]=8;w[0x24]=6;w[0xa3]=0;
    assert(!vintage_tn_friends_local_rf_entry(0x847e));
    w[0x24]=8;
    assert(!vintage_tn_friends_local_rf_entry(0x820c));
    vintage_t7_set_rom_bank(1);
    assert(!vintage_tn_friends_local_rf_entry(0x847e));
    vintage_t7_set_rom_bank(0);
    assert(vintage_tn_friends_local_rf_entry(0x847e));
    fv8_id recipient;unsigned op;bool addressed;
    assert(vintage_tn_friends_local_snapshot(&list,&actual,&recipient,&op,&addressed));
    assert(op==3&&!addressed&&fv8_equal(&actual,&player));
    assert(vintage_tn_friends_local_cancel());
    assert(!vintage_tn_friends_local_rf_entry(0x847e));
    vintage_tn_friends_bump_reset();vintage_t7_release();
}

static fv8_id alias(unsigned ch){
    fv8_id old=player;memcpy(old.name,player.name+1,7);old.name[7]=ch;return old;
}
static void record(const char *dir,fv8_id key,fv8_id id,bool pending){
    fs_disk d;assert(fs_disk_open(&d,dir,&key));
    fs_journal j=d.journal;j.sequence++;
    if(pending){j.has_pending=true;j.pending=id;}
    else j.meta.virtual_id[j.meta.count++]=id;
    assert(fs_disk_commit(&d,dir,&j));
}
static void recovery(void){
    const char *dir="profiles";assert(!mkdir(dir,0700));
    fv8_id child=alias(5),teen=alias(8),adult=alias(25);
    fv8_list native={.count=3,.row={{real,37,2},{alice,15,20},{bob,6,8}}};
    record(dir,child,alice,false);record(dir,teen,bob,true);
    fv8_id removed=real;removed.name[0]=9;record(dir,adult,removed,false);
    /* Untrusted index with the same player's ID must not mark a real contact. */
    fv8_id broken=alias(18);record(dir,broken,real,false);
    char path[FS_PATH_CAP];assert(fs_disk_path(path,dir,&broken,0));
    FILE *f=fopen(path,"r+b");assert(f&&fputc(0,f)==0&&!fclose(f));
    fp_state a,b;uint8_t msg[24]={5,6};
    assert(fp_init(&a,&child,&alice)&&fp_receive_message(&a,msg,1));
    a.stock[0]=2;a.married=1;assert(fp_disk_commit(dir,&a));
    assert(fp_init(&b,&teen,&bob)&&fp_receive_message(&b,msg,1));
    assert(fp_stage(dir,&b,45,0x1357));
    fs_disk d;assert(fs_disk_open(&d,dir,&player)&&d.slot<0);
    assert(fv8_import_legacy(&d,dir,&native,45,0x1357));
    assert(d.slot>=0&&d.journal.meta.count==2&&fv8_meta_find(&d.journal.meta,&real)<0);
    fs_selector sel;assert(fs_begin(&sel,&native,&d.journal.meta,&player,NULL,7,1));
    assert(sel.known_count==2&&sel.known[0]==1&&sel.known[1]==2);
    fs_known(&sel);assert(fs_choose(&sel,0)&&fv8_equal(&sel.candidate.identity,&alice));
    assert(fs_revalidate(&sel,&native,&player,NULL,7));
    fp_disk copy;assert(fp_disk_open(&copy,dir,&player,&alice)&&copy.slot>=0);
    assert(copy.state.stock[0]==2&&copy.state.married&&copy.state.delivered==1);
    assert(fp_disk_open(&copy,dir,&player,&bob)&&copy.state.delivered==1);
    assert(!memcmp(copy.state.messages[0],msg,sizeof msg));
    assert(fp_disk_open(&copy,dir,&child,&alice)&&fp_same(&copy.state,&a));
    assert(fp_path(path,dir,&teen,NULL,0)&&!access(path,F_OK));
    /* Delete Alice, load again. A stale legacy entry cannot come back. */
    fv8_list less={.count=2,.row={{real,37,2},{bob,6,8}}};
    fs_journal j;assert(fs_journal_reconcile(&j,&d.journal,&less));
    assert(fs_disk_commit(&d,dir,&j)&&fs_disk_open(&d,dir,&player));
    assert(fv8_import_legacy(&d,dir,&native,45,0x1357));
    assert(d.journal.meta.count==1&&fv8_meta_find(&d.journal.meta,&alice)<0);
    /* Different checkpoint: never replay a letter, touch a guest save or overwrite a newer peer. */
    dir="other";assert(!mkdir(dir,0700));
    record(dir,teen,bob,false);assert(fp_stage(dir,&b,45,0x1357));
    assert(fs_disk_open(&d,dir,&player)&&fv8_import_legacy(&d,dir,&native,45,0x1358));
    assert(fp_disk_open(&copy,dir,&player,&bob)&&copy.slot<0&&!copy.state.delivered);
    assert(!fp_recover(dir,&teen,45,0x1358));
    assert(fp_recover(dir,&teen,45,0x1357)&&fp_recover(dir,&teen,45,0x1357));
    assert(fp_disk_open(&copy,dir,&teen,&bob)&&copy.state.delivered==1);
}
static void gifts_and_capacity(void){
    fp_state s;assert(fp_init(&s,&player,&alice));
    uint8_t stock[FP_ITEMS]={0},out[2];fp_exchange x;
    for(unsigned k=0;k<FP_ITEMS;k++){
        memset(s.stock,0,sizeof s.stock);s.stock[k]=1;
        assert(fp_plan_receive(&s,stock,k,&x,out)&&x.item==k);
        assert(out[0]==(k<30?0:k<60?1:2)&&out[1]==k%60);
        assert(!fp_commit_exchange(&s,&x,0)&&fp_commit_exchange(&s,&x,1));
        assert(!fp_commit_exchange(&s,&x,1));
        stock[k]=1;
        assert(fp_plan_give(&s,stock,out[0],out[1],&x)&&x.item==k);
        assert(fp_commit_exchange(&s,&x,0)&&s.stock[k]==1);stock[k]=0;
    }
    fv8_list list={.count=20};fv8_meta m={.profile=player,.count=20};
    for(unsigned i=0;i<20;i++){
        fv8_id id=alice;id.id[0]=20+i;id.name[0]=i;
        m.virtual_id[i]=id;list.row[i]=(fv8_record){id,13,i+1};
    }
    fs_selector sel;assert(fs_begin(&sel,&list,&m,&player,NULL,7,1));
    assert(fs_choose(&sel,0)&&sel.state==FS_FULL);
    fs_known(&sel);
    for(unsigned j=0;j<6;j++)assert(fs_choose(&sel,3));
    assert(fs_choose(&sel,1)&&fv8_equal(&sel.candidate.identity,&m.virtual_id[19]));
    list.count=19;
    assert(!fs_revalidate(&sel,&list,&player,NULL,7)&&fv8_reconcile(&m,&list)==1);
    for(unsigned i=37;i<=38;i++){
        list.row[0].character=i;
        assert(fs_begin(&sel,&list,&m,&player,NULL,0x10,2));
        assert(fs_random_sender(&sel,0)&&sel.candidate.character==i);
    }
}
int main(void){
    profiles();recovery();gifts_and_capacity();return 0;
}
