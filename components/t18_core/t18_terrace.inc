// SPDX-License-Identifier: GPL-3.0-or-later
/* Moon Terrace looks up 29 firmware functions at launch, comparing
 * every byte in a 1 MiB window with every unresolved pattern. Group the
 * candidates by prefix. Only advance over definite misses. All matches,
 * results, timeouts, animations and input remain with the guest. */
#define TERRACE_LOOKUP 0x207f1e88u
static __attribute__((noinline)) unsigned terrace_scan(arm7_t *c,int32_t left,
                                                       uint32_t a,uint32_t b,uint32_t d)
{
    const uint32_t *r=c->r;
    const uint8_t *dlc=t18_fblk[0x7f],*sys=t18_fblk[0];
    const uint32_t pos=r[5],out=r[6]-0xf8000000u;
    enum { entries=29, work=32 };
    if(left<work*16 || !dlc || !sys || c->watch || t18_r64.radio || !t18_r64.fill ||
       pos-0x20100000u>=0x100000u || r[4]>=entries ||
       out>T18_SRAM_SIZE-entries*4 || (out&3u) || t18_hole_n(out,entries*4) ||
       r[7]!=r[6]+entries*4u || r[8]!=0x207f33b0u+entries*8u || r[9]!=0x20000671u ||
       r[10]!=r[6]+entries*4u)return 0;
    const uint32_t stops[3]={a,b,d};
    for(unsigned i=0;i<3;i++)
        if(stops[i]-0x207f1e80u<0xe0u || stops[i]-0x20000670u<16u)return 0;
    if(memcmp(dlc,"TAMAGO",6) || memcmp(dlc+0x34,"moon_terrace",13) ||
       ld32(sys+0x670)!=0x78184b02u || ld32(sys+0x674)!=0x0fc00680u ||
       ld16(sys+0x678)!=0x4770u)return 0;
    /* The Thumb helper polls bit 5 once per pass. Yield on the tick,
     * and never run a batch through an interrupt deadline. */
    uint32_t flag=ld32(sys+0x67c)-0xf8000000u;
    if(flag>=T18_SRAM_SIZE || t18_hole_n(flag,1) || (t18_sram[flag]&32u))return 0;
    uint32_t h=2166136261u;
    for(unsigned i=0x1e80;i<0x1f60;i+=4)h=(h^ld32(dlc+i))*16777619u;
    if(h!=0x8396f197u)return 0;
    /* Include no cached pointers or addresses. A fresh invocation works
     * after a reset, a slot replacement or a restore during the lookup. */
    const unsigned off=pos&65535u;
    unsigned limit=(unsigned)left/work;
    if(limit>2048)limit=2048;
    if(limit>65536u-off)limit=65536u-off;
    const uint8_t *bank=t18_fblk[(pos-0x20000000u)>>16];
    if(!bank || limit<2u)return 0;
    uint8_t head[256]={0},next[entries],second[entries];
    unsigned found=0;
    for(unsigned j=0;j<entries;j++){
        if(ld32(t18_sram+out+j*4)){++found;continue;}
        const uint8_t *pair=dlc+0x33b0+j*8;
        unsigned key=ld32(pair)-0x207f0000u,len=ld32(pair+4);
        if(len<2u || len>64u || key>65536u-len)return 0;
        unsigned bucket=dlc[key];
        second[j]=dlc[key+1];
        next[j]=head[bucket];
        head[bucket]=(uint8_t)(j+1);
    }
    if(found!=r[4])return 0;
    /* Leave the last complete pass in ARM, including the final scratch
     * registers at a bank boundary. Any two-byte hit takes the normal
     * comparison path, even if the rest of the pattern will differ. */
    unsigned count=0;
    for(;count+1<limit;count++){
        unsigned idx=head[bank[off+count]];
        while(idx){
            if(bank[off+count+1]==second[idx-1])goto candidate;
            idx=next[idx-1];
        }
    }
candidate:
    c->r[5]+=count;
    return count*work;
}
