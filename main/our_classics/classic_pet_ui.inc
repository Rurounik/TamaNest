/* Optional host-side Classic thumbnails. No ROM identification cache, no
 * changes to the fixed registry, no SD reads or writes while a game runs. */
#include "classic_pet_detect.h"
#define VP_MAGIC 0x31545056u /* VPT1 */
typedef struct {uint32_t magic;int16_t age;uint8_t w,h;uint16_t px[VP_N];} vp_record;
static EXT_RAM_BSS_ATTR vp_detector s_vp_detector;
static EXT_RAM_BSS_ATTR vp_cut s_vp_cut;
static EXT_RAM_BSS_ATTR vp_record s_vp_record;
static EXT_RAM_BSS_ATTR uint8_t s_vp_dots[VP_N];
static int64_t s_vp_start,s_vp_next,s_vp_quiet;
static bool s_vp_ready, s_vp_done;
#define VP_WALK_EXTRA 3
#define VP_WALK_MAGIC 0x31575056u /* VPW1: optional genuine animation frames */
static EXT_RAM_BSS_ATTR vp_record s_vp_walk[VP_WALK_EXTRA];
static unsigned s_vp_nwalk;
static bool s_vp_loading, s_vp_load_prepared;
static const char *s_vp_load_slug,*s_vp_load_name;
static int64_t s_vp_load_draw;
static uint32_t vp_picture_hash(const vp_record *r){
    uint32_t h=2166136261u;h=(h^r->w)*16777619u;h=(h^r->h)*16777619u;
    for(unsigned i=0;i<(unsigned)r->w*r->h;i++){h=(h^(r->px[i]&255u))*16777619u;h=(h^(r->px[i]>>8))*16777619u;}
    return h;
}
static bool vp_same(const vp_record *a,const vp_record *b){return a->w==b->w&&a->h==b->h&&!memcmp(a->px,b->px,2u*a->w*a->h);}
/* Keep only cuts resembling the first confirmed moving pet. Compare silhouettes
 * at normalized coordinates; align the direction with the first cut. */
static bool vp_match(const vp_record *a,vp_record *b){
    if(abs((int)a->w-b->w)>4||abs((int)a->h-b->h)>4)return false;
    unsigned both[2]={0},either[2]={0};
    for(int y=0;y<16;y++)for(int x=0;x<16;x++){
        bool u=a->px[(y*a->h/16)*a->w+x*a->w/16]!=PET_KEY;
        for(int flip=0;flip<2;flip++){
            int bx=x*b->w/16;if(flip)bx=b->w-1-bx;
            bool v=b->px[(y*b->h/16)*b->w+bx]!=PET_KEY;
            both[flip]+=u&&v;either[flip]+=u||v;
        }
    }
    unsigned m=both[1]*either[0]>both[0]*either[1]?1u:0u;
    if(!either[m]||both[m]*100u<either[m]*55u)return false;
    if(m)for(unsigned y=0;y<b->h;y++)for(unsigned x=0;x<b->w/2;x++){
        unsigned l=y*b->w+x,r=y*b->w+b->w-1-x;uint16_t q=b->px[l];b->px[l]=b->px[r];b->px[r]=q;
    }
    return true;
}
static void vp_begin(void){vp_reset(&s_vp_detector);s_vp_ready=false;s_vp_done=false;s_vp_nwalk=0;s_vp_start=esp_timer_get_time();s_vp_next=s_vp_start+2000000LL;s_vp_quiet=s_vp_next;}
static bool vp_due(bool clear){
    if(s_vp_done||(s_vp_ready&&s_vp_nwalk>=VP_WALK_EXTRA))return false;
    int64_t t=esp_timer_get_time();
    if(t-s_vp_start>60000000LL){s_vp_done=true;return false;}
    if(!clear||s_keys){s_vp_quiet=t+2000000LL;return false;}
    if(t<s_vp_next||t<s_vp_quiet)return false;
    s_vp_next=t+250000LL;return true;
}
static void vp_observe(const uint8_t *dots,int w,int h,uint16_t ink){
    if(s_vp_ready&&s_vp_nwalk>=VP_WALK_EXTRA)return;
    if(!vp_feed(&s_vp_detector,dots,w,h,esp_timer_get_time(),&s_vp_cut))return;
    vp_record *r=s_vp_ready?&s_vp_walk[s_vp_nwalk]:&s_vp_record;
    r->magic=VP_MAGIC;r->w=s_vp_cut.w;r->h=s_vp_cut.h;r->age=-1;
    if(ink==PET_KEY)ink=0xF81Eu;
    for(int i=0;i<r->w*r->h;i++)r->px[i]=s_vp_cut.dots[i]?ink:PET_KEY;
    if(!s_vp_ready){s_vp_ready=true;return;}
    if(!vp_match(&s_vp_record,r)||vp_same(&s_vp_record,r))return;
    for(unsigned i=0;i<s_vp_nwalk;i++)if(vp_same(&s_vp_walk[i],r))return;
    s_vp_nwalk++;
}
static void vp_rows(const uint32_t *rows,bool clear,uint16_t ink){
    if(!vp_due(clear))return;
    for(int y=0;y<16;y++)for(int x=0;x<32;x++)s_vp_dots[y*32+x]=(rows[y]>>x)&1u;
    vp_observe(s_vp_dots,32,16,ink);
}
static void vp_path(char *p,size_t n,const char *slug){snprintf(p,n,CL_BASE "cache/%s.vpet",slug);}
static bool vp_read(const char *slug,vp_record *r){
    char p[128];vp_path(p,sizeof p,slug);FILE *f=fopen(p,"rb");if(!f)return false;
    bool ok=fread(r,1,8,f)==8&&r->magic==VP_MAGIC&&r->w<=VP_W&&r->h<=VP_H&&((r->w&&r->h)||(!r->w&&!r->h))&&r->age>=-1&&r->age<=99;
    if(ok)ok=fread(r->px,2,(size_t)r->w*r->h,f)==(size_t)r->w*r->h&&fgetc(f)==EOF&&!ferror(f);
    fclose(f);return ok;
}
static void vp_walk_path(char *p,size_t n,const char *slug){snprintf(p,n,CL_BASE "cache/%s.vwalk",slug);}
static void vp_walk_remove(const char *slug){char p[128];vp_walk_path(p,sizeof p,slug);unlink(p);}
static void vp_remove(const char *slug){char p[128];vp_path(p,sizeof p,slug);unlink(p);vp_walk_remove(slug);}
static void vp_walk_commit(const char *slug){
    /* Preserve R12 .vpet format. A separate optional animation is bound to
     * the exact primary image hash, so stale/partial files cannot be used. */
    if(!s_vp_nwalk){
        char path[128];vp_walk_path(path,sizeof path,slug);FILE *old=fopen(path,"rb");
        uint32_t hdr[3];bool keep=old&&fread(hdr,sizeof hdr,1,old)==1&&hdr[0]==VP_WALK_MAGIC&&hdr[1]==vp_picture_hash(&s_vp_record)&&hdr[2]>0&&hdr[2]<=VP_WALK_EXTRA;
        if(old)fclose(old);
        if(!keep)vp_walk_remove(slug);
        return;
    }
    char p[128],tmp[136];vp_walk_path(p,sizeof p,slug);snprintf(tmp,sizeof tmp,"%s.tmp",p);
    FILE *f=fopen(tmp,"wb");if(!f)return;
    uint32_t hd[3]={VP_WALK_MAGIC,vp_picture_hash(&s_vp_record),s_vp_nwalk};
    bool ok=fwrite(hd,sizeof hd,1,f)==1;
    for(unsigned i=0;i<s_vp_nwalk&&ok;i++){
        const vp_record *r=&s_vp_walk[i];size_t n=8+2u*r->w*r->h;ok=fwrite(r,1,n,f)==n;
    }
    if(fclose(f)!=0)ok=false;
    if(ok){if(rename(tmp,p)!=0){unlink(p);if(rename(tmp,p)!=0)unlink(tmp);}}else unlink(tmp);
}
static void vp_load_pic(PetPic *p,const vp_record *r){
    p->magic=PET_MAGIC;p->w=r->w;p->h=r->h;p->x=p->y=0;
    memcpy(p->px,r->px,2u*r->w*r->h);
}
static void vp_loader_end(void){
    if(s_vp_load_prepared){s_load_pet_on=false;s_load_fr_n=0;s_load_t0=0;}
    s_vp_loading=false;s_vp_load_prepared=false;
}
/* For the fastest Classics do not even open the visual sidecar. Only prepare
 * a picture after genuine loading has taken 90 ms. No mandatory extra frame. */
static void vp_loader_begin(const char *slug,const char *name){
    vp_loader_end();
    if(s_loader!=2)return;
    s_vp_loading=true;s_vp_load_draw=esp_timer_get_time();
    s_vp_load_slug=slug;s_vp_load_name=name;
}
static bool vp_loader_prepare(const char *slug,const char *name){
    if(!vp_read(slug,&s_vp_record)||!s_vp_record.w||!s_vp_record.h)return false;
    if(!s_load_pet)s_load_pet=heap_caps_malloc(sizeof *s_load_pet,MALLOC_CAP_SPIRAM);
    if(!s_load_pet)return false;
    vp_load_pic(s_load_pet,&s_vp_record);s_load_fr_n=0;s_load_pet_on=true;
    char p[128];vp_walk_path(p,sizeof p,slug);FILE *f=fopen(p,"rb");
    if(f){
        uint32_t hd[3];bool ok=fread(hd,sizeof hd,1,f)==1&&hd[0]==VP_WALK_MAGIC&&hd[1]==vp_picture_hash(&s_vp_record)&&hd[2]>0&&hd[2]<=VP_WALK_EXTRA;
        if(ok){
            if(!s_load_fr[0])s_load_fr[0]=heap_caps_malloc(sizeof(PetPic),MALLOC_CAP_SPIRAM);
            ok=s_load_fr[0]!=NULL;if(ok){vp_load_pic(s_load_fr[0],&s_vp_record);s_load_fr_n=1;}
        }
        for(unsigned i=0;ok&&i<hd[2];i++){
            vp_record *r=&s_vp_walk[i];ok=fread(r,1,8,f)==8&&r->magic==VP_MAGIC&&r->w>0&&r->w<=VP_W&&r->h>0&&r->h<=VP_H;
            if(ok)ok=fread(r->px,2,(size_t)r->w*r->h,f)==(size_t)r->w*r->h;
            if(ok){if(!s_load_fr[i+1])s_load_fr[i+1]=heap_caps_malloc(sizeof(PetPic),MALLOC_CAP_SPIRAM);ok=s_load_fr[i+1]!=NULL;}
            if(ok){vp_load_pic(s_load_fr[i+1],r);s_load_fr_n++;}
        }
        if(!ok||fgetc(f)!=EOF||ferror(f))s_load_fr_n=0;
        fclose(f);
    }
    snprintf(s_loading_name,sizeof s_loading_name,"%s",name);s_loading_tip=s_loading_tip2=NULL;
    s_vp_load_prepared=true;return true;
}
static void vp_loader_step(int percent){
    if(!s_vp_loading)return;
    int64_t now=esp_timer_get_time();
    if(now-s_vp_load_draw<90000LL)return; /* no wait or forced final frame */
    if(!s_vp_load_prepared&&!vp_loader_prepare(s_vp_load_slug,s_vp_load_name)){vp_loader_end();return;}
    s_vp_load_draw=esp_timer_get_time();draw_loading_raw(percent);
}
static void vp_commit(const char *slug,int age){
    if(!s_vp_ready){if(age<0)return;if(!vp_read(slug,&s_vp_record)){s_vp_record.magic=VP_MAGIC;s_vp_record.w=s_vp_record.h=0;}}
    s_vp_record.age=(int16_t)age;
    mkdir(CL_BASE "cache",0777);char p[128],tmp[136];vp_path(p,sizeof p,slug);snprintf(tmp,sizeof tmp,"%s.tmp",p);
    FILE *f=fopen(tmp,"wb");if(!f)return;
    size_t n=8+2*(size_t)s_vp_record.w*s_vp_record.h;bool ok=fwrite(&s_vp_record,1,n,f)==n;
    if(fclose(f)!=0)ok=false;
    if(ok){if(rename(tmp,p)!=0){unlink(p);if(rename(tmp,p)!=0){unlink(tmp);ok=false;}}}else unlink(tmp);
    if(ok&&s_vp_ready)vp_walk_commit(slug);
}
/* Only documented original Epson age addresses, never inspect unknown MODs. */
static int vp_age(int game,const ep_state *s,const uint8_t *rom,uint32_t size){
    if(game<0||game>=CL_COUNT)return -1;
    unsigned a,b;
    switch(game){case 0:case 1:case 9:case 10:case 11:case 12:case 13:a=0x05e;b=0x05f;break;
    case 2:a=0x05c;b=0;break;case 4:a=0x079;b=0x07a;break;
    case 6:case 7:case 8:a=0x054;b=0x055;break;default:return -1;}
    if(size!=cl_games[game].size||cl_crc32(rom,size)!=cl_games[game].crc)return -1;
    unsigned x=s->ram[a]&15u,y=b?s->ram[b]&15u:0;return x<=9&&y<=9?(int)(10*y+x):-1;
}
