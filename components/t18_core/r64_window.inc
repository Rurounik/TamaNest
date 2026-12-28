// SPDX-License-Identifier: GPL-3.0-or-later
/* Adapter between the R63 scanline compositor and the Wavie T18 interpreter.
 * This file is included after the original HLE. Unknown routines keep it. */
#include "r64_rows.inc"
R64Window t18_r64;
static uint8_t r64_saved[14];
void t18_r64_reset(void)
{
    t18_r64=(R64Window){0};
    memset(r64_saved,0,sizeof r64_saved);
    hv.on=0;
    t18_hle_pc=t18_pix_pc=1;
    pix_row_y=UINT32_MAX;
}

static uint32_t r64_hash(const uint8_t *p,unsigned len)
{
    uint32_t h=2166136261u;
    for(unsigned i=0;i<len;i+=4)h=(h^g32(p+i))*16777619u;
    return h;
}

/* A v1 snapshot already carries the register file and the partially
 * written SRAM. Use only the inert start marker and LCD parameter slots
 * 4..15 in its serialized copy. The live LCD uses 0..3 for CASET/RASET.
 * Keep the file size, section offsets and all physical registers. */
void t18_r64_checkpoint(uint8_t *s, uint8_t *lcd)
{
    const R64Window *v=&t18_r64;
    if(!v->fill || (!v->job && !v->invalid && !v->pending))return;
    s[0]='R';s[1]='6';s[2]='4';
    s[3]=(uint8_t)(v->job | (v->invalid?8:0) | (v->pending?16:0));
    if(v->job){
        uint8_t *p=lcd+4;
        /* Four 7-bit coordinates plus the next 7-bit scanline.
         * Store the top three bits alongside the job flags. */
        uint64_t coords=v->line;
        for(int i=3;i>=0;i--)coords=(coords<<7)|v->call[i];
        uint32_t low=(uint32_t)coords;
        s[3]|=(uint8_t)((coords>>32)<<5);
        memcpy(p,&low,4);memcpy(p+4,&v->sp,4);memcpy(p+8,&v->lr,4);
    }
}
void t18_r64_restore(const uint8_t *s, const uint8_t *lcd)
{
    t18_r64_reset();
    const uint8_t *p=lcd+4;
    const uint8_t *q=p-5; /* R60-63 kept a cursor at lcd_cmd+1. */
    if(!memcmp(s,"R64",3)){
        r64_saved[0]=s[3]&31u;
        if(s[3]&7u){
            uint64_t coords=(uint64_t)(s[3]>>5)<<32 | g32(p);
            for(unsigned i=0;i<4;i++,coords>>=7)r64_saved[i+2]=coords&127u;
            r64_saved[1]=(uint8_t)coords;
            memcpy(r64_saved+6,p+4,8);
        }
    }else if(!memcmp(q,"N60R",4)){
        memcpy(r64_saved,q+4,14);
        r64_saved[0]|=(q[18]?8u:0u)|(q[19]?16u:0u);
    }else r64_saved[0]=16; /* completed image from older Wavie versions */
}
void t18_r64_bind(void)
{
    R64Window *v=&t18_r64;
    const uint32_t fill=t18_hle_pc;
    if(fill-R64_RAM<166 || fill-R64_RAM>T18_SRAM_SIZE-488u ||
       t18_pix_pc-R64_RAM>T18_SRAM_SIZE-(hv.kind==1?304u:636u) ||
       hv.fbv-R64_RAM>T18_SRAM_SIZE-4u ||
       hv.lo-R64_RAM>T18_SRAM_SIZE-2u || hv.tr-R64_RAM>T18_SRAM_SIZE-0x620u)return;
    const uint8_t *raw=sp_(fill-166);
    uint32_t sig=2166136261u;
    for(unsigned i=0;i<144;i+=2)
        if(i!=48&&i!=80&&i!=82)sig=(sig^g16(raw+i))*16777619u;
    if(sig!=0xf6743b6du || bl_tgt(fill-166+80)!=t18_pix_pc ||
       lit(fill-166+48)!=hv.fbv)return;
    if(hv.kind==1 && bl_tgt(t18_pix_pc+228)-R64_RAM>T18_SRAM_SIZE-220u)return;
    v->fill=fill;v->raw=fill-166;
    v->layout=hv.kind;v->direct=hv.en;
    v->list=hv.L+hv.cnt;v->blend=hv.lo;v->rgb=hv.tr+hv.toff;
    v->fill_hash=r64_hash(sp_(fill),488);
    v->pixel_hash=r64_hash(sp_(t18_pix_pc),hv.kind==1?304:636);
    if(hv.kind==1){
        v->helper=bl_tgt(t18_pix_pc+228);
        v->helper_hash=r64_hash(sp_(v->helper),220);
    }
    v->raw_hash=r64_hash(raw,144);
    uint8_t p[sizeof r64_saved];
    memcpy(p,r64_saved,sizeof p);
    memset(r64_saved,0,sizeof r64_saved);
    v->invalid=(p[0]&8u)!=0;v->pending=(p[0]&16u)!=0&&!v->invalid;
    v->source=g32(sp_(hv.fbv));
    unsigned job=p[0]&7u;
    if(!job || job>4 || p[1]<p[2] || p[1]>p[3] || p[3]>127 ||
       p[4]>p[5] || p[5]>127 || (v->source&1) ||
       v->source-R64_RAM>T18_SRAM_SIZE-32768)return;
    uint32_t sp=g32(p+6),lr=g32(p+10);
    if((sp&3)||sp-R64_RAM>T18_SRAM_SIZE||!lr)return;
    v->job=job;v->line=p[1];v->sp=sp;v->lr=lr;
    for(unsigned i=0;i<4;i++)v->call[i]=p[2+i];
}

/* Execute only a recognized call. The first entry records the whole
 * rectangle and subsequent IRQ returns resume at a row boundary. */
static int r64_draw(arm7_t *c,uint64_t target)
{
    R64Window *v=&t18_r64;
    uint32_t *r=c->r;
    bool raw=r[15]==v->raw;
    if(c->watch || v->job>=3)return 0;
    if(!v->job) {
        uint32_t addr=g32(sp_(hv.fbv));
        /* Empty progress bars legitimately request an inverted range
         * (for example x=41..40). Let the ROM take its own no-op path.
         * It is neither a picture nor a change in the drawing code. */
        if(r[0]>r[1] || r[2]>r[3]){
            arm7_step(c);
            return 1;
        }
        if(r[1]>127 || r[3]>127 || (addr&1)||addr-R64_RAM>T18_SRAM_SIZE-32768||
           r64_hash(sp_(v->fill),488)!=v->fill_hash||
           r64_hash(sp_(t18_pix_pc),hv.kind==1?304:636)!=v->pixel_hash||
           (v->helper&&r64_hash(sp_(v->helper),220)!=v->helper_hash)||
           (raw&&r64_hash(sp_(v->raw),144)!=v->raw_hash)){
            t18_r64_reset();
            return 0;
        }
        v->source=addr;v->line=r[0];v->sp=r[13];v->lr=r[14];
        memcpy(v->call,r,16);v->job=raw?2u:1u;
    }
    if(v->lr!=r[14]||v->sp!=r[13]||memcmp(v->call,r,16)||
       raw!=(v->job==2))return 0;
    const unsigned width=r[3]-r[2]+1;
    uint16_t *out=(uint16_t *)(t18_sram+(v->source-R64_RAM));
    do {
        uint16_t *line=out+128*v->line;
        uint16_t original=line[r[3]];
        r64_row(v,v->line,r[2],r[3],line);
        c->cycles+=(uint64_t)(width*32+8)*c->cyc_mult;
        if(v->line==r[1]){
            /* Run the final pixel and epilogue on Wavie's CPU. Interrupts
             * may still preempt the return. No frame until it returns. */
            line[r[3]]=original;
            r[0]=r[1];r[2]=r[3];v->job+=2;
            arm7_step(c);
            break;
        }
        v->line++;
    } while(c->cycles<target);
    return 1;
}

static void r64_finish(arm7_t *c)
{
    R64Window *v=&t18_r64;
    bool rgb=v->job==3;
    v->job=0;v->invalid=!rgb;
    if(!rgb){v->pending=false;return;}
    if(!v->pending)v->started=c->cycles;
    v->changed=c->cycles;v->pending=true;
    v->full=v->call[0]==0&&v->call[1]==127&&v->call[2]==0&&v->call[3]==127;
    v->windows++;
    hv.a0=v->call[0];hv.a1=v->call[1];hv.a2=v->call[2];hv.a3=v->call[3];
#if defined(T18_HLE_COUNT) || defined(T18_HLE_CHECK)
    t18_hle_n++;
#endif
    t18_hle_done++;
    if(t18_hle_done_fn)t18_hle_done_fn();
}
