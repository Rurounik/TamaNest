#ifdef ESP_PLATFORM
#include "esp_attr.h"
#define VC_EXT EXT_RAM_BSS_ATTR
#else
#define VC_EXT
#endif
/* TamaNest R2e: in-memory Pebble compatibility adapter for the GPLv3 T7 core.
 * No NVS writes and no ROM auto-load; caller owns the ROM and SD checkpoints. */
#include "pebble_compat.h"
#include "tn_t7_port.h"
#include <stdarg.h>
static const uint8_t *tn_rom;
static size_t tn_size;
VC_EXT static uint8_t tn_ee[4096];
static uint16_t tn_mask;
void vintage_tn_t7_bind(const uint8_t *rom,size_t size){tn_rom=rom;tn_size=size;tn_mask=0;memset(tn_ee,0,sizeof tn_ee);}
void vintage_tn_t7_ee_export(uint8_t out[TN_T7_EE_BYTES]){out[0]=(uint8_t)tn_mask;out[1]=(uint8_t)(tn_mask>>8);memcpy(out+2,tn_ee,sizeof tn_ee);}
void vintage_tn_t7_ee_import(const uint8_t in[TN_T7_EE_BYTES]){tn_mask=(uint16_t)(in[0]|((uint16_t)in[1]<<8));memcpy(tn_ee,in+2,sizeof tn_ee);}
void vintage_tama_log(const char *fmt,...){(void)fmt;}
void vintage_t7_compat_set_rom_path(const char *path){(void)path;}
void vintage_t7_compat_set_eeprom_path(const char *ns){(void)ns;}
ResHandle vintage_resource_get_handle(int id){return id==RESOURCE_ID_TAMA_ROM&&tn_rom?1:0;}
size_t vintage_resource_size(ResHandle h){return h==1?tn_size:0;}
size_t vintage_resource_load_byte_range(ResHandle h,size_t off,uint8_t *out,size_t n){
    if(h!=1||!tn_rom||!out||off>tn_size)return 0;
    if(n>tn_size-off)n=tn_size-off;
    memcpy(out,tn_rom+off,n);return n;
}
const uint8_t *vintage_t7_compat_rom_mapped(void){return tn_rom;}
static int page(uint32_t k){return k>=100&&k<116?(int)(k-100):-1;}
bool vintage_persist_exists(uint32_t key){int p=page(key);return p>=0&&(tn_mask&(1u<<p))!=0;}
int vintage_persist_read_data(uint32_t key,void *buf,size_t n){int p=page(key);if(p<0||!buf||!vintage_persist_exists(key))return -1;if(n>256)n=256;memcpy(buf,tn_ee+256*p,n);return (int)n;}
status_t vintage_persist_write_data(uint32_t key,const void *buf,size_t n){int p=page(key);if(p<0||!buf||n!=256)return -1;memcpy(tn_ee+256*p,buf,n);tn_mask|=(uint16_t)(1u<<p);return S_SUCCESS;}
status_t vintage_persist_delete(uint32_t key){int p=page(key);if(p<0)return -1;tn_mask&=(uint16_t)~(1u<<p);memset(tn_ee+256*p,0,256);return S_SUCCESS;}
void vintage_persist_flush_to_disk(void){} /* actual SD checkpoint handled by UI task */
int vintage_persist_page_count(void){return 16;}
int vintage_persist_page_size(void){return 256;}
int vintage_persist_backup_page(int p,uint8_t *out){return p>=0&&p<16?vintage_persist_read_data(100u+(unsigned)p,out,256):-1;}
void vintage_persist_restore_page(int p,const uint8_t *in){if(p>=0&&p<16)(void)vintage_persist_write_data(100u+(unsigned)p,in,256);}

/* Friends-only availability switch. Called before task launch or by CPU owner. */
#include "friends_v8_native.h"
extern uint8_t *vintage_g_static_rom;
extern uint32_t vintage_g_t7_static_off;
bool vintage_tn_friends_v8_limit(bool unlimited){
    return tn_size==786432u&&vintage_g_t7_static_off==0x4000u&&
        tn_fv8_apply_limit(vintage_g_static_rom,0x4000,true,unlimited);
}
