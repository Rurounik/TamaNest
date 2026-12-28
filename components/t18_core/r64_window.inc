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

#define R65_PAN_TICKS (426u*96000u)
#define R65_EXIT_TICKS (374u*96000u)
static void r65_motion(R64Window *v, uint64_t now);
static inline bool r65_whole(const R64Window *v)
{
    return v->call[0]==0 && v->call[1]==127 && v->call[2]==0 && v->call[3]==127;
}

/* A v1 snapshot already carries the register file and the partially
 * written SRAM. Use only the inert start marker and LCD parameter slots
 * 4..15 in its serialized copy. The live LCD uses 0..3 for CASET/RASET.
 * Keep the file size, section offsets and all physical registers. */
void t18_r64_checkpoint(uint8_t *s, uint8_t *lcd, uint64_t cycles)
{
    const R64Window *v=&t18_r64;
    /* A full-window cursor has four constant coordinates. Only while
     * panning, store elapsed master ticks in those 28 bits. Do not
     * serialize a host timestamp, or change the layout of a v1 save. */
    const uint64_t age=cycles-v->scroll_end;
    const bool motion=v->scroll_end && !v->radio && age<R65_PAN_TICKS &&
                      (!v->job || r65_whole(v));
    if(!v->fill || (!v->job && !v->invalid && !v->pending && !motion))return;
    s[0]='R';s[1]='6';s[2]=motion?'5':'4';
    s[3]=(uint8_t)(v->job | (v->invalid?8:0) | (v->pending?16:0));
    if(v->job || motion){
        uint8_t *p=lcd+4;
        /* Four 7-bit coordinates plus the next 7-bit scanline.
         * Store the top three bits alongside the job flags. */
        uint64_t coords=v->line;
        if(motion)coords=age | (v->job ? coords<<28 : 0);
        else for(int i=3;i>=0;i--)coords=(coords<<7)|v->call[i];
        uint32_t low=(uint32_t)coords;
        s[3]|=(uint8_t)((coords>>32)<<5);
        memcpy(p,&low,4);
        if(v->job){memcpy(p+4,&v->sp,4);memcpy(p+8,&v->lr,4);}
    }
}
void t18_r64_restore(const uint8_t *s, const uint8_t *lcd, uint64_t cycles)
{
    t18_r64_reset();
    const uint8_t *p=lcd+4;
    const uint8_t *q=p-5; /* R60-63 kept a cursor at lcd_cmd+1. */
    if(!memcmp(s,"R64",3) || !memcmp(s,"R65",3)){
        r64_saved[0]=s[3]&31u;
        uint64_t coords=(uint64_t)(s[3]>>5)<<32 | g32(p);
        if(s[2]=='5'){
            const unsigned age=coords&0xfffffffu;
            if(age<R65_PAN_TICKS && cycles>age)t18_r64.scroll_end=cycles-age;
            coords=(coords & ~0xfffffffull) | (127u<<7) | (127u<<21);
            /* Between steps the entire previous picture is still current. */
            if(!(s[3]&15u))r64_saved[0]|=16u;
        }
        if(s[3]&7u){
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
    r65_motion(v,0);
}

/* A downloaded destination runs out of the active staging bank, for
 * either location slot. Only pace the repeated pose WITH the item and
 * its sign on screen. Text boxes, arrivals and item changes are free.
 * No cart addresses or firmware language tests. */
static uint32_t r66_hut_item(const R64Window *v,const uint8_t *head)
{
    if(*head<7 || v->list-R64_RAM>T18_SRAM_SIZE-144u)return 0;
    const uint8_t *bg=head+4+20, *sign=bg+3*20, *item=sign+2*20;
    if((g32(bg)>>16)!=0x207fu || (g32(sign)>>16)!=0x207fu ||
       (g32(item)>>16)!=0x207fu || !r64_enabled(v,sign) || !r64_enabled(v,item) ||
       sign[8]!=128 || sign[9]!=28 || g16(sign+6)!=2 ||
       item[8]!=40 || item[9]!=40 || g16(item+4)!=44 || g16(item+6)!=48)return 0;
    const uint8_t *place=t18_fblk[0x7f];
    if(!place || memcmp(place,"TAMAGO",6) || memcmp(place+0x34,"magic_hut",10))return 0;
    return g32(item);
}

#define R66_CHOICE_TICKS (250u*96000u)

/* M!X Melody, Dept. Store and Park, measured between LCD window ends:
 * 425-427 ms across the scrolling street, 373-374 ms into the destination.
 * Match the layer geometry, not an edition, a PC or an item/menu index.
 * Only a full RGB pass with a 192x128 background covering the viewport
 * over a 128x128 backdrop is a pan. No cost for the first response.
 * The CPU still services all scheduled events between scanlines. */
static void r65_motion(R64Window *v, uint64_t now)
{
    v->panorama=false;
    v->item=0;
    v->row_ticks=0;
    if(v->radio || !(v->job&1u) || !r65_whole(v) ||
       v->list-R64_RAM>T18_SRAM_SIZE-44u)return;
    const uint8_t *head=sp_(v->list), *a=head+4,*b=a+20;
    if(*head<3 || !r64_enabled(v,a) || !r64_enabled(v,b) ||
       g32(a+4) || a[8]!=128 || a[9]!=128 || g16(b+6) || b[9]!=128 ||
       (g16(b+14)&(4096|64)))return;
    const int x=(int16_t)g16(b+4);
    v->panorama=b[8]==192 && x>=-64 && x<=0;
    if(x==0 && b[8]==128 && (g32(b)>>16)==0x207fu){
        uint32_t id=r66_hut_item(v,head);
        if(id){
            if(v->choice==id && v->choice_end && now>=v->key_until)v->row_ticks=R66_CHOICE_TICKS/128u;
            v->item=id;
            return;
        }
    }
    /* One line at a time, in 96 MHz master ticks. Never stretch the
     * game's own waits when they are already longer than this draw. */
    if(v->scroll_end && now>=v->key_until){
        if(v->panorama)v->row_ticks=R65_PAN_TICKS/128u;
        else if(b[8]==128 && x==0)v->row_ticks=R65_EXIT_TICKS/128u;
    }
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
        r65_motion(v,c->cycles);
    }
    if(v->lr!=r[14]||v->sp!=r[13]||memcmp(v->call,r,16)||
       raw!=(v->job==2))return 0;
    /* Refuse a malformed layer table before indexing guest memory,
     * including a partial window resumed from an older snapshot. */
    unsigned list=v->list-R64_RAM;
    if(list>T18_SRAM_SIZE-4u || 20u*t18_sram[list]>T18_SRAM_SIZE-list-4u){
        t18_r64_reset();
        return 0;
    }
    const unsigned width=r[3]-r[2]+1;
    uint16_t *out=(uint16_t *)(t18_sram+(v->source-R64_RAM));
    /* During an actual cut the ROM polls briefly between two draws. A
     * full-price fill could cover the entire key event. Return the CPU
     * sooner for this edge only. IRQ deadlines and debounce stay intact. */
    const bool cutting=v->key_until && !v->radio && c->cycles<v->key_until;
    const bool response=v->response_until && c->cycles<v->response_until &&
                        !raw && !v->radio && !v->row_ticks && !v->panorama && !v->item;
    const unsigned cost=width*(cutting?4u:response?16u:32u)+8u;
    R68Colours colours={0};
    colours.low=t18_sram[v->blend-R64_RAM];
    colours.high=t18_sram[v->blend-R64_RAM+1];
    colours.shared=(v->rgb+1536u<=v->source || v->source+32768u<=v->rgb) &&
                   (v->blend+2u<=v->source || v->source+32768u<=v->blend);
    do {
        if(v->row_ticks && !v->radio){
            uint64_t start=v->item?v->choice_end:v->scroll_end;
            uint64_t due=start+(v->line+1u)*v->row_ticks;
            if(c->cycles<due){
                c->cycles=due<target?due:target;
                if(c->cycles>=target)return 1;
            }
        }
        uint16_t *line=out+128*v->line;
        uint16_t original=line[r[3]];
        r64_row(v,v->line,r[2],r[3],line,&colours);
        c->cycles+=(uint64_t)cost*c->cyc_mult;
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
    if(rgb)v->response_until=0;
    v->job=0;v->invalid=!rgb;
    if(!rgb){v->pending=false;return;}
    /* The release window ends with the first changed item / destination.
     * Stay on the last complete image during the short intermediate poses.
     * A rejected press falls back to normal pacing after the deadline. */
    if(v->radio || c->cycles>=v->key_until ||
       (!v->panorama && (!v->item || v->item!=v->choice)))v->key_until=0;
    v->choice=v->radio ? 0 : v->item;
    v->choice_end=v->choice ? c->cycles : 0;
    v->scroll_end=v->panorama && !v->radio && !v->key_until ? c->cycles : 0;
    if(!v->pending)v->started=c->cycles;
    v->changed=c->cycles;v->pending=!v->key_until;
    v->full=r65_whole(v);
    v->windows++;
    hv.a0=v->call[0];hv.a1=v->call[1];hv.a2=v->call[2];hv.a3=v->call[3];
#if defined(T18_HLE_COUNT) || defined(T18_HLE_CHECK)
    t18_hle_n++;
#endif
    t18_hle_done++;
    if(t18_hle_done_fn)t18_hle_done_fn();
}
