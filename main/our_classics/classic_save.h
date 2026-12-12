#ifndef TN_CLASSIC_SAVE_H
#define TN_CLASSIC_SAVE_H
#include "epson6200.h"
#include "classic_render.h"
#include <stdio.h>
#include <errno.h>
#include <unistd.h>
/* Private format, never touches /sdcard/saves for Colour games. Two independent slots. */
typedef struct {uint32_t magic,version,rom_crc,sequence,size,crc; } cl_save_hdr;
#define CL_SAVE_MAGIC 0x31534354u /* TCS1 */
static inline bool cl_state_valid(const ep_state *s){
    if(s->pc>8191||s->npc>8191||s->x>4095||s->y>4095||s->a>15||s->b>15||s->f>15||s->halt>1||s->delay>1||s->sound_on>1||s->sound_live>1||s->env_step>7||s->shot>2048||s->env_count>4096||s->swl>9||s->swh>9||s->illegal||s->osc_phase<0||s->osc_phase>1600000||s->sw_phase<0||s->sw_phase>32768||s->tm_phase<0||s->tm_phase>128||s->pt_phase<0||s->pt_phase>128)return false;
    for(unsigned k=0;k<sizeof s->ram;k++)if(s->ram[k]>15)return false;
    for(unsigned k=0;k<sizeof s->vram;k++)if(s->vram[k]>15)return false;
    for(unsigned k=0;k<sizeof s->io;k++)if(s->io[k]>15)return false;
    return true;
}
/* 1 valid, 0 absent, -1 corrupt / incompatible / I/O error. */
static int cl_save_read(const char *path,uint32_t rom,ep_state *out,uint32_t *seq){
    FILE *f=fopen(path,"rb");if(!f)return errno==ENOENT?0:-1;
    cl_save_hdr h;bool ok=fread(&h,1,sizeof h,f)==sizeof h && h.magic==CL_SAVE_MAGIC && h.version==1 && h.rom_crc==rom && h.sequence!=0 && h.size==sizeof *out && fread(out,1,sizeof *out,f)==sizeof *out && fgetc(f)==EOF && !ferror(f) && h.crc==cl_crc32(out,sizeof *out) && cl_state_valid(out);fclose(f);if(!ok)return -1;*seq=h.sequence;return 1;
}
static bool cl_save_write_buf(const char *path,uint32_t rom,const ep_state *s,uint32_t seq,ep_state *verify){
    if(!seq||!cl_state_valid(s))return false;
    cl_save_hdr h={CL_SAVE_MAGIC,1,rom,seq,sizeof *s,cl_crc32(s,sizeof *s)};
    FILE *f=fopen(path,"wb");if(!f)return false;
    bool ok=fwrite(&h,1,sizeof h,f)==sizeof h && fwrite(s,1,sizeof *s,f)==sizeof *s && fflush(f)==0 && fsync(fileno(f))==0;
    if(fclose(f)!=0)ok=false;
    if(!ok)return false;
    uint32_t found=0;return cl_save_read(path,rom,verify,&found)==1&&found==seq&&memcmp(s,verify,sizeof *s)==0;
}
static inline bool cl_save_write(const char *path,uint32_t rom,const ep_state *s,uint32_t seq){
    ep_state verify;return cl_save_write_buf(path,rom,s,seq,&verify);
}
/* Digimon: one ordinary .sav per ROM name. The guest state already has
 * 16-bit PC/NPC and stack storage; no expanded ROM bytes are serialized. */
static inline bool cl_dm_state_valid(const ep_state *s,uint32_t size){
    if(size==EP_ROM_BYTES)return cl_state_valid(s);
    if(size!=EP_ROM_EXPANDED_BYTES||s->pc>0x3fff||s->npc>0x3fff||s->delay>4)return false;
    /* Reuse the original checks, except for the far PC/prefix/stack metadata. */
    if(s->x>4095||s->y>4095||s->a>15||s->b>15||s->f>15||s->halt>1||s->sound_on>1||s->sound_live>1||s->env_step>7||s->shot>2048||s->env_count>4096||s->swl>9||s->swh>9||s->illegal||s->osc_phase<0||s->osc_phase>1600000||s->sw_phase<0||s->sw_phase>32768||s->tm_phase<0||s->tm_phase>128||s->pt_phase<0||s->pt_phase>128)return false;
    for(unsigned k=0;k<sizeof s->ram;k++)if(s->ram[k]>15&&(k>=256||(s->ram[k]&0xc0u)!=0x80u))return false;
    for(unsigned k=0;k<sizeof s->vram;k++)if(s->vram[k]>15)return false;
    for(unsigned k=0;k<sizeof s->io;k++)if(s->io[k]>15)return false;
    return true;
}
static int cl_dm_save_read(const char *path,uint32_t size,ep_state *s){
    FILE *f=fopen(path,"rb");if(!f)return errno==ENOENT?0:-1;
    /* Read both the raw guest state and the previous TCS1 header + state.
     * The ROM filename selects the save. No ROM CRC or payload CRC check. */
    bool ok=false;
    if(fseek(f,0,SEEK_END)==0){
        long bytes=ftell(f);
        if(fseek(f,0,SEEK_SET)==0){
            if(bytes==(long)sizeof *s){
                ok=fread(s,1,sizeof *s,f)==sizeof *s;
            }else if(bytes==(long)(sizeof(cl_save_hdr)+sizeof *s)){
                cl_save_hdr h;
                ok=fread(&h,1,sizeof h,f)==sizeof h && h.magic==CL_SAVE_MAGIC &&
                   h.version==1 && h.size==sizeof *s && fread(s,1,sizeof *s,f)==sizeof *s;
            }
        }
    }
    ok=ok&&fgetc(f)==EOF&&!ferror(f)&&cl_dm_state_valid(s,size);
    fclose(f);return ok?1:-1;
}
static bool cl_dm_save_write(const char *path,uint32_t size,const ep_state *s){
    if(!cl_dm_state_valid(s,size))return false;
    FILE *f=fopen(path,"wb");if(!f)return false;
    bool ok=fwrite(s,1,sizeof *s,f)==sizeof *s&&fflush(f)==0&&fsync(fileno(f))==0;
    if(fclose(f)!=0)ok=false;
    return ok;
}
#endif
