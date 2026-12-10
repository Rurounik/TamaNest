/* R2i: display-only palettes. Index zero is the approved R2f reference. */
#ifndef TN_CLASSIC_PALETTE_H
#define TN_CLASSIC_PALETTE_H
#include <stdint.h>
#include <stdbool.h>
#define CL_PAL_COUNT 11
#define CL_PAL_CUSTOM CL_PAL_COUNT
#define CL_SWATCH_COUNT 64
/* Keep IDs 0..11 (CUSTOM=11) stable. Extra presets are Friends/Tama-Go only. */
#define CL_PAL_EXTRA_FIRST (CL_PAL_CUSTOM+1)
#define CL_PAL_EXTRA_COUNT 12
#define CL_PAL_TOTAL (CL_PAL_EXTRA_FIRST+CL_PAL_EXTRA_COUNT)
static const uint16_t cl_swatches[CL_SWATCH_COUNT]={0xffffu,0xef7du,0xce99u,0xad55u,0x73aeu,0x4228u,0x2104u,0x0000u,0xff99u,0xe673u,0xdd6cu,0xb3c8u,0x9286u,0xe513u,0xcb0cu,0x89a8u,0xe796u,0xae4eu,0x754cu,0x43eau,0x2288u,0xa718u,0x65d4u,0x23f1u,0xd75fu,0x9ddcu,0x5c39u,0x3272u,0xd65eu,0xb4bbu,0x82d4u,0x49acu,
    0xf800u, 0xfa00u, 0xfc00u, 0xfde0u, 0xffe0u, 0xbfe0u, 0x87e0u, 0x07e0u, 0x07f0u, 0x07ffu, 0x041fu, 0x001fu, 0x401fu, 0x801fu, 0xb81fu, 0xf81fu,
    0xf810u, 0xfa10u, 0xfc10u, 0xfd08u, 0xfef0u, 0xdff0u, 0x87f0u, 0x87f7u, 0x87ffu, 0x85ffu, 0x841fu, 0xbc1fu, 0xfc1fu, 0x8000u, 0x0300u, 0x0010u};
static inline unsigned cl_swatch_nearest(uint16_t c){
    unsigned best=0,dist=~0u;
    for(unsigned i=0;i<CL_SWATCH_COUNT;i++){
        uint16_t v=cl_swatches[i];int r=(int)(c>>11)-(int)(v>>11),g=(int)((c>>5)&63)-(int)((v>>5)&63),b=(int)(c&31)-(int)(v&31);
        unsigned d=(unsigned)(4*r*r+g*g+4*b*b);if(d<dist){dist=d;best=i;}
    }return best;
}
static const char *const cl_pal_names[CL_PAL_TOTAL]={"ORIGINAL","LCD GREEN","LCD GRAY","BLUE","BERRY","AMBER","MINT","LAVENDER","SEPIA","OCEAN","SUNSET","CUSTOM 4 TONES",
    "RUBY", "TANGERINE", "LEMON", "LIME", "EMERALD", "CYAN", "ROYAL BLUE", "INDIGO", "VIOLET", "MAGENTA", "CHERRY", "RAINBOW"};
static const uint16_t cl_pal_rgb[CL_PAL_COUNT-1][4]={
    {0xd734u, 0xa5ecu, 0x4bc7u, 0x21c5u},
    {0xe73bu, 0xb5d6u, 0x6baeu, 0x2166u},
    {0xd79fu, 0x965du, 0x43d7u, 0x214bu},
    {0xff1du, 0xe518u, 0xa271u, 0x4909u},
    {0xff77u, 0xee0eu, 0xbba6u, 0x5183u},
    {0xd7dcu, 0x8656u, 0x3c2fu, 0x1229u},
    {0xef1fu, 0xbd9du, 0x8335u, 0x396du},
    {0xf719u, 0xc550u, 0x8348u, 0x4184u},
    {0xd7beu, 0x8639u, 0x3bb3u, 0x19aau},
    {0xff58u, 0xf570u, 0xc2acu, 0x5149u}
};
static const uint16_t cl_pal_extra[CL_PAL_EXTRA_COUNT][4]={
    {0xff7du, 0xfcf3u, 0xe1a6u, 0x6842u}, /* RUBY */
    {0xff9bu, 0xfe10u, 0xf3c4u, 0x7181u}, /* TANGERINE */
    {0xfffbu, 0xff4eu, 0xd560u, 0x6281u}, /* LEMON */
    {0xf7fcu, 0xd7b1u, 0x85c4u, 0x3ac1u}, /* LIME */
    {0xe7fdu, 0x9735u, 0x24cau, 0x1265u}, /* EMERALD */
    {0xe7ffu, 0x875du, 0x1cd4u, 0x0a6bu}, /* CYAN */
    {0xef9fu, 0x9dbfu, 0x3b1cu, 0x196fu}, /* ROYAL BLUE */
    {0xef7fu, 0xad1eu, 0x5a58u, 0x28eeu}, /* INDIGO */
    {0xf77fu, 0xc51du, 0x8a39u, 0x490du}, /* VIOLET */
    {0xff7eu, 0xf51au, 0xca13u, 0x68cau}, /* MAGENTA */
    {0xff7eu, 0xfd16u, 0xda0du, 0x70a6u}, /* CHERRY */
    {0xffdcu, 0xfe29u, 0x2d33u, 0x5190u}, /* RAINBOW */
};
/* UI task only: the emulator never consults this setting. */
static unsigned cl_pal_selected;
static bool cl_pal_yas;
static uint16_t cl_pal_custom[4];
static bool cl_pal_custom_valid;
static const uint16_t cl_pal_t7_original[4]={0xbdd5u,0x9caeu,0x6b6au,0x18c3u};
static inline bool cl_pal_four(int game){return game==101||game==102;}
static inline unsigned cl_pal_channel(uint16_t c,unsigned ch){return ch==0?c>>11:ch==1?(c>>5)&63u:c&31u;}
static inline uint16_t cl_pal_set_channel(uint16_t c,unsigned ch,unsigned value){
    unsigned shift=ch==0?11u:ch==1?5u:0u,mask=ch==1?63u:31u;
    return (uint16_t)((c&~(mask<<shift))|((value&mask)<<shift));
}
static inline unsigned cl_pal_menu_count(int game){return cl_pal_four(game)?CL_PAL_TOTAL:CL_PAL_COUNT;}
static inline unsigned cl_pal_valid(unsigned p){return p<CL_PAL_COUNT?p:0;}
static inline bool cl_pal_preset_valid(int game,unsigned p){return p<CL_PAL_COUNT||(cl_pal_four(game)&&p>=CL_PAL_EXTRA_FIRST&&p<CL_PAL_TOTAL);}
static inline unsigned cl_pal_load_valid(int game,int32_t p,bool custom_valid){
    if(p==CL_PAL_CUSTOM&&cl_pal_four(game)&&custom_valid)return CL_PAL_CUSTOM;
    return cl_pal_preset_valid(game,(unsigned)p)?(unsigned)p:cl_pal_valid((unsigned)p);
}
/* Same screen footprint as the old 8x4 grid: eight rows fit without covering the footer. */
static inline void cl_swatch_rect(unsigned index,int *x,int *y,int *w,int *h){
    *x=16+(int)(index%8)*26;*y=43+(int)(index/8)*17;*w=24;*h=15;
}
static inline uint16_t cl_pal_pick(unsigned v,uint16_t fallback){
    if(cl_pal_selected==CL_PAL_CUSTOM)return cl_pal_custom[v&3u];
    if(cl_pal_selected>=CL_PAL_EXTRA_FIRST&&cl_pal_selected<CL_PAL_TOTAL)return cl_pal_extra[cl_pal_selected-CL_PAL_EXTRA_FIRST][v&3u];
    return cl_pal_selected<CL_PAL_COUNT&&cl_pal_selected?cl_pal_rgb[cl_pal_selected-1][v&3u]:fallback;
}
#endif
