/* Friends E9B7AB38: runtime views into the already-loaded player ROM.
 * No bitmap or font bytes are distributed. Stage/gender metadata and native
 * graphic offsets only. Frame-0 offsets: WavieGotchi/TamaNest 1.9.1
 * main/classic/friends_link.c (Rurounik's E656 reverse engineering).
 * Font offsets: Friends V8 Implementation Handover R2, section 12.
 * The UI owns this view; bind before starting CPU task, unbind before freeing ROM. */
#ifndef TN_FV8_ASSETS_H
#define TN_FV8_ASSETS_H
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
typedef struct { uint8_t stage,gender; uint32_t sprite_offset; } fv8_character;
static const fv8_character fv8_characters[39] = {
    [1]={1,0,0x058000},
    [2]={1,1,0x0586c0},
    [3]={2,0,0x058d80},
    [4]={2,0,0x05948e},
    [5]={2,1,0x059b9c},
    [6]={2,1,0x05a2aa},
    [7]={3,0,0x05a9b8},
    [8]={3,0,0x05b47a},
    [9]={3,0,0x05bf3c},
    [10]={3,1,0x05c9fe},
    [11]={3,1,0x05d4c0},
    [12]={3,1,0x05df82},
    [13]={4,0,0x060000},
    [14]={4,0,0x060eb6},
    [15]={4,0,0x061d6c},
    [16]={4,0,0x062c22},
    [17]={4,0,0x063ad8},
    [18]={4,0,0x06498e},
    [19]={4,0,0x065844},
    [20]={4,0,0x0666fa},
    [21]={4,0,0x068000},
    [22]={4,0,0x068eb6},
    [23]={4,1,0x069d6c},
    [24]={4,1,0x06ac22},
    [25]={4,1,0x06bad8},
    [26]={4,1,0x06c98e},
    [27]={4,1,0x06d844},
    [28]={4,1,0x06e6fa},
    [29]={4,1,0x070000},
    [30]={4,1,0x070eb6},
    [31]={4,1,0x071d6c},
    [32]={4,1,0x072c22},
    [33]={4,1,0x073ad8},
    [34]={4,1,0x07498e},
    [35]={4,1,0x075844},
    [36]={4,1,0x0766fa},
    [37]={4,0,0x079c44},
    [38]={4,1,0x079c44},
};

#define FV8_ROM_FONT4 0x80000u
#define FV8_ROM_FONT6 0x8011du
#define FV8_ROM_NAMES 0x209c6u
static const uint8_t *fv8_asset_rom;
static inline size_t fv8_font_offset(bool title,unsigned k){
    return title?FV8_ROM_FONT6+16u*k:FV8_ROM_FONT4+7u*k;
}
static inline bool fv8_record_ok(const uint8_t *rom,size_t size,size_t off,unsigned w,unsigned h){
    size_t n=2u+((w+3u)/4u)*h;
    return rom&&off<=size&&n<=size-off&&rom[off]==w&&rom[off+1]==h;
}
static inline bool fv8_assets_bind(const uint8_t *rom,size_t size){
    fv8_asset_rom=NULL;
    if(!rom||size!=786432u)return false;
    for(unsigned i=0;i<36;i++){
        if(!fv8_record_ok(rom,size,fv8_font_offset(false,i),4,5)||
           !fv8_record_ok(rom,size,fv8_font_offset(true,i),6,7))return false;
    }
    for(unsigned i=1;i<=38;i++){
        unsigned w=i<=6?12u:i<=12?14u:20u;
        if(!fv8_record_ok(rom,size,fv8_characters[i].sprite_offset,w,w))return false;
    }
    for(unsigned i=0;i<20;i++){
        bool nonempty=false;
        for(unsigned j=0;j<8;j++){
            unsigned c=rom[FV8_ROM_NAMES+8u*i+j];
            if(c>26)return false;
            if(c<26)nonempty=true;
        }
        if(!nonempty)return false;
    }
    fv8_asset_rom=rom;
    return true;
}
static inline void fv8_assets_unbind(void){fv8_asset_rom=NULL;}
static inline const uint8_t *fv8_font_data(bool title,unsigned k){
    return fv8_asset_rom&&k<36?fv8_asset_rom+fv8_font_offset(title,k)+2:NULL;
}
static inline const uint8_t *fv8_sample_name(unsigned k){
    return fv8_asset_rom&&k<20?fv8_asset_rom+FV8_ROM_NAMES+8u*k:NULL;
}
static inline int fv8_sprite_pixel(unsigned c,int x,int y){
    if(!fv8_asset_rom||c<1||c>38||x<0||y<0)return -1;
    const uint8_t *p=fv8_asset_rom+fv8_characters[c].sprite_offset;
    unsigned w=p[0],h=p[1];
    if((unsigned)x>=w||(unsigned)y>=h)return -1;
    return (p[2+(unsigned)y*((w+3)/4)+(unsigned)x/4]>>(6-2*(x%4)))&3;
}
#endif
