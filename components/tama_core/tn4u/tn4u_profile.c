/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "tn4u_profile.h"
#include <stdio.h>
#include <string.h>
static uint16_t le16(const uint8_t *p){return (uint16_t)(p[0]|((uint16_t)p[1]<<8));}
static uint32_t le32(const uint8_t *p){return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
static bool fingerprint(FILE *f,uint32_t *out){
 /* Cover all code examined by the desktop discovery tool. Read only; no guest flash state. */
 const uint32_t offsets[]={0x400000,0x4c0000,0x4f0000,0x500000,0x510000};
 uint8_t buf[512];uint32_t h=2166136261u;
 for(unsigned i=0;i<sizeof offsets/sizeof offsets[0];i++){
  if(fseek(f,(long)offsets[i],SEEK_SET))return false;
  for(unsigned k=0;k<65536/sizeof buf;k++){
   if(fread(buf,1,sizeof buf,f)!=sizeof buf)return false;
   for(unsigned j=0;j<sizeof buf;j++)h=(h^buf[j])*16777619u;
  }
 }*out=h;return true;
}
static const tn4u_native_profile native_plus={"4U+ EN",{0x142e,0x3fd4,0x3fd2,0x0e84,0x0df7},0x024f6310u,0x0251651eu,0x025140bcu,0x024f74a4u,0x11e2,0x11ad,0x0e8c,0x1440,0x4377,0x138a};
static const tn4u_native_profile native_4u={"4U v001",{0x1522,0x4028,0x4026,0x0f8c,0x0f01},0x024c68c4u,0x024eba5eu,0x024e9612u,0x024c77b0u,0x12ea,0x12b5,0x0f94,0x1534,0x43c7,0x1492};
static bool code_block(FILE *f,long offset,uint32_t expected){
 uint8_t buf[512];uint32_t h=2166136261u;
 if(fseek(f,offset,SEEK_SET))return false;
 for(unsigned k=0;k<65536/sizeof buf;k++){
  if(fread(buf,1,sizeof buf,f)!=sizeof buf)return false;
  for(unsigned j=0;j<sizeof buf;j++)h=(h^buf[j])*16777619u;
 }return h==expected;
}
bool tn4u_profile_load_native(const char *path,tn4u_room *room,uint32_t *root,uint32_t *browser,const tn4u_native_profile **native){
 memset(room,0,sizeof *room);*root=0;*browser=0;*native=NULL;
 /* R07: exact 4U+ code fingerprint from the supplied English ROM. The
  * verified symbols are non-contiguous, so never apply R06's guessed layout.
  * Match the ROM on SD, not live XIP instruction bytes. */
 FILE *known=fopen(path,"rb");
 if(known){uint8_t vec[4];uint32_t h=0;
  bool read=!fseek(known,0,SEEK_END)&&ftell(known)==0x800000&&!fseek(known,0x400000,SEEK_SET)&&fread(vec,1,4,known)==4;
  uint32_t reset=read?le32(vec):0;
  if(read&&(reset==0x024f6256u||reset==0x024c680au)&&fingerprint(known,&h)){
   if(reset==0x024f6256u&&h==0x3e2edc33u)*native=&native_plus;
   /* TamaNest 2026-12-19: 4U+ EN and JP dumps with the Japanese block 0x4f; the native return addresses were
    * checked to sit on the same call sequences. */
   else if(reset==0x024f6256u&&(h==0x5360e05bu||h==0x6e1cfc2eu))*native=&native_plus;
   else if(reset==0x024c680au&&h==0x1197ab47u&&code_block(known,0x4d0000,0x60b4b734u)&&code_block(known,0x4e0000,0x8fa244d6u))*native=&native_4u;
   /* R42: Mr.Blinky English 4U, same native room addresses verified separately. */
   else if(reset==0x024c680au&&h==0xb6e01e5fu&&code_block(known,0x4d0000,0x617ae4e5u)&&code_block(known,0x4e0000,0x740a6c12u))*native=&native_4u;
  }
  fclose(known);
  if(*native){*room=(*native)->room;*root=(*native)->root;*browser=(*native)->browser;return true;}
 }
 char side[192];int n=snprintf(side,sizeof side,"%s.tn4u",path);if(n<0||(size_t)n>=sizeof side)return false;
 uint8_t p[32];FILE *f=fopen(side,"rb");if(!f)return false;
 bool ok=fread(p,1,sizeof p,f)==sizeof p&&fgetc(f)==EOF&&!ferror(f);fclose(f);
 if(!ok||memcmp(p,"TN4UR06\0",8)||le16(p+26))return false;
 uint32_t reset=le32(p+8),signature=le32(p+12),b=le32(p+28);
 if(reset!=0x024f6256u&&reset!=0x024c680au)return false;
 if(b&&(reset!=0x024f6256u||b<0x02514854u||b>=0x0251674au||(b&1)))return false;
 tn4u_room r={0};r.idle=le16(p+16);r.view=le16(p+18);r.icon=le16(p+20);r.comm=le16(p+22);r.notice=le16(p+24);
 if(r.idle||r.view||r.icon||r.comm||r.notice){
  if(r.idle<0x1000||r.idle>=0x4f00||r.icon<0x1000||r.icon>=0x4efc||(r.icon&1)||r.view!=r.icon+2||r.comm+2!=r.idle||r.notice+3!=r.idle||!(r.icon==r.idle+1||r.icon==r.idle+2))return false;
 }
 f=fopen(path,"rb");if(!f)return false;
 uint8_t vec[4];uint32_t h=0;ok=!fseek(f,0,SEEK_END)&&ftell(f)==0x800000&&!fseek(f,0x400000,SEEK_SET)&&fread(vec,1,4,f)==4&&le32(vec)==reset&&fingerprint(f,&h)&&h==signature;fclose(f);
 if(!ok)return false;
 *room=r;*root=reset==0x024f6256u?0x024f6310u:0x024c68c4u;*browser=b;return true;
}

bool tn4u_profile_load(const char *path,tn4u_room *room,uint32_t *root,uint32_t *browser){
 const tn4u_native_profile *native=NULL;return tn4u_profile_load_native(path,room,root,browser,&native);
}
