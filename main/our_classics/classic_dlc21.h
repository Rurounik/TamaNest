#pragma once
/* Raw figure dumps and Friends code files. No save or guest RAM edits. */
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#define CX_FIG_MAX (4u*1024u*1024u+64u)
static inline bool cx_fig_header(const uint8_t *p,size_t n){
    return p && n>=64 && n<=CX_FIG_MAX && p[1]==0xaa && p[2]==0x55 && p[17]==0xaa && p[18]==0x55;
}
/* Match Paramix's dump-tool trailer handling, without dropping any repeated
 * address space or trailing zero bytes from a full dump. */
static inline size_t cx_fig_size(size_t n){
    if(n<64||n>CX_FIG_MAX)return 0;
    size_t p=1;while(p<=n/2)p*=2;
    return p>=0x40000u && n-p<=64u ? p:n;
}
static inline bool cx_friend_code(const uint8_t *p,size_t n,char out[15]){
    size_t k=0; if(!p||!out||n>128)return false;
    for(size_t i=0;i<n;i++){
        unsigned c=p[i];if(c==' '||c=='\r'||c=='\n'||c=='\t')continue;
        if(c>='a'&&c<='z')c-=32;
        if(!((c>='A'&&c<='Z')||(c>='0'&&c<='9'))||k>=14)return false;
        out[k++]=(char)c;
    }
    out[k]=0;return k==14;
}
