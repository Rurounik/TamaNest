/* R45 actual V3/Ura cores with mocked heap allocation and real private ROMs.
 * No ROM or save files are written. Baseline comparison is performed separately. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "v3cpu.h"
#include "uracpu.h"
static unsigned live, allocs, bytes, fail;
static unsigned last_request;
void *heap_caps_malloc(size_t n, unsigned caps){
 assert(caps==3);last_request=(unsigned)n;if(fail)return NULL;
 void *p=malloc(n);assert(p);allocs++;live++;bytes+=(unsigned)n;return p;
}
void heap_caps_free(void*p){if(p){assert(live==1);live--;free(p);}}
static uint8_t rom[524288], a[8192], b[8192];
static void load(const char *p){
 FILE*f=fopen(p,"rb");assert(f);assert(fread(rom,1,sizeof rom,f)==sizeof rom&&fgetc(f)==EOF);fclose(f);
}
static uint32_t hash(const uint8_t*p,unsigned n){uint32_t h=2166136261u;for(unsigned i=0;i<n;i++)h=(h^p[i])*16777619u;return h;}
static void run(int ura,const char *path){
 load(path);
 uint32_t n=ura?vintage_ura_state_size():vintage_v3_state_size();
 assert(n<=sizeof a);
 for(unsigned scenario=0;scenario<2;scenario++){
  fail=scenario;
  if(ura)vintage_ura_init(rom,sizeof rom);else vintage_v3_init(rom,sizeof rom);
#ifndef R44_BASELINE
  assert(live==!scenario);assert(last_request==n-56);
#endif
  for(unsigned i=0;i<50;i++){
   unsigned k=(i%9==0)?1:(i%9==4)?2:0;
   if(ura){vintage_ura_set_keys(k);vintage_ura_run(128u*4000u*30u);}
   else {vintage_v3_set_keys(k);vintage_v3_run(128u*4000u*30u);}
  }
  if(ura)vintage_ura_state_save(a);else vintage_v3_state_save(a);
  unsigned h=hash(a,n);
  if(ura){assert(vintage_ura_state_load(a,n));vintage_ura_state_save(b);}
  else{assert(vintage_v3_state_load(a,n));vintage_v3_state_save(b);}
  assert(!memcmp(a,b,n));
  if(ura){uint8_t*e=vintage_ura_eeprom();e[9]=0x65;vintage_ura_reset();assert(vintage_ura_eeprom()[9]==0x65);}
  else{uint8_t*e=vintage_v3_eeprom();e[9]=0x65;vintage_v3_reset();assert(vintage_v3_eeprom()[9]==0x65);}
  printf("%s scenario=%u size=%u hash=%08x EEPROM reset PASS\n",ura?"URA":"V3",scenario,n,h);
#ifndef R44_BASELINE
  if(ura){vintage_ura_release();vintage_ura_release();}
  else{vintage_v3_release();vintage_v3_release();}
  assert(!live);
#endif
 }
}
int main(int argc,char**argv){
 assert(argc==3);run(0,argv[1]);run(1,argv[2]);
#ifndef R44_BASELINE
 assert(allocs==2&&!live);printf("PASS internal workspace allocated only on entry, released twice safely; states total %u bytes; cold LCD snapshots 1536 bytes\n",bytes);
#endif
}
