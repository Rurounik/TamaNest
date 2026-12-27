// SPDX-License-Identifier: GPL-3.0-or-later
/* Nest ON sprite engine. The cartridge supplies layer records, image rows
 * and palette planes. No titles, filenames, key state or menu coordinates.
 * Render back to front into a private line. Commit only complete windows. */
#include "nest.h"
static u32 literal(const u8 *op){
    if((word16(op)&0xf800)!=0x4800)return 0;
    u32 off=(((u32)(op-t18_sram)+4)&~3u)+4*op[0];
    return t18_sram_rd(off,4);
}
static u32 branch(const u8 *p){
    if((word16(p)&0xf800)!=0xf000||(word16(p+2)&0xf800)!=0xf800)return 0;
    i32 h=(i32)((u32)word16(p)<<21)>>9;
    return NR+(u32)(p-t18_sram)+4+h+2*(word16(p+2)&2047);
}
/* Thumb fingerprints have relocation fields normalized so that an image
 * moving in SRAM does not change the instruction sequence being validated. */
static u32 signature(const u8 *s,unsigned bytes){
    u32 h=2166136261u;
    for(unsigned i=0;i<bytes;i+=2){
        unsigned q=word16(s+i),group=q>>11;
        if(group==30){q=0xf000;i+=2;}
        if(group==9)q=0x4800;
        if(group==15&&((q>>6)&31)<=8)q&=0xf83f;
        h=16777619u*(h^q);
    }
    return h;
}
static u32 exact(const u8 *p,unsigned n){
    u32 h=2166136261u;
    for(unsigned i=0;i<n;i+=4)h=16777619u*(h^word32(p+i));
    return h;
}
static bool ram(u32 p,u32 n){return p-NR<=T18_SRAM_SIZE-n;}
void nest_detect(tg18_t *m){
    Canvas *v=&m->v;
    v->search=m->cpu.cycles+MASTER/(m->cpu.cycles<MASTER/2?60:2);
    for(unsigned offset=256;offset<=T18_SRAM_SIZE-512;offset+=2){
        const u8 *p=t18_sram+offset;
        if(word16(p)!=0xb5f0||word16(p+2)!=0x465f||word16(p+12)!=0xb08b)continue;
        u32 fn=signature(p,488);
        bool direct=fn==0x464c7d05u;
        if(!direct&&fn!=0x9b253dfau)continue;
        if(direct&&(word16(p-64)!=0x43c0||word16(p+182)!=0xd483))continue;
        u32 addr=branch(p+176);
        if(!ram(addr,640))continue;
        const u8 *pixel=t18_sram+(addr-NR);
        bool type1=word16(pixel+12)==0xb087;
        u32 code=signature(pixel,type1?304:636);
        if(type1){
            u32 helper=branch(pixel+228);
            if(code!=(direct?0xdc63d806:0xc86488cf)||!ram(helper,220)||
                signature(t18_sram+(helper-NR),220)!=0xed689851u)continue;
        }else if(direct?code!=0x184f8f38:(code!=0xab5abe09&&code!=0x8e15598c))continue;
        u32 list=literal(pixel+(type1?16:14)),fb=literal(p+110),tr=literal(p+70),mix=literal(p+214);
        if(!ram(list,5136)||!ram(fb,4)||!ram(tr,1568)||!ram(mix,2))continue;
        if(literal(pixel+(type1?58:570))!=fb||literal(p+74)!=tr+512||
           literal(p+(direct?204:202))!=tr+1024||literal(p+226)!=mix+1)continue;
        v->list=list+(type1?8:4);v->fb=fb;v->rgb=tr+((word16(p+(direct?192:188))>>6)&31);
        v->layout=type1?1:2;v->direct=direct;v->blend=mix;
        const u8 *raw=p-166;
        u32 sig=2166136261u;
        for(int i=0;i<144;i+=2)
            if(i!=48&&i!=80&&i!=82)sig=(sig^word16(raw+i))*16777619u;
        v->rawStore=sig==0xf6743b6d && branch(raw+80)==addr && literal(raw+48)==fb?
            NR+offset-166:0;
        /* After identification even relocations must stay unchanged. */
        v->pixel=addr;v->signature=exact(p,488);v->fill=NR+offset;
        v->pixel_crc=exact(pixel,type1?304:636);
        v->helper=type1?branch(pixel+228):0;
        if(type1)v->helper_crc=exact(t18_sram+(v->helper-NR),220);
        v->raw_crc=exact(raw,144);
        break;
    }
}
static inline unsigned byteAt(u32 addr){
    const u8 *p=map(addr,1);
    return p?*p:addr-CART<8388608?255:0;
}
static inline u16 colour(const Canvas *v,unsigned i,unsigned y){
    const u8 *t=map(v->rgb+i,1025);
    unsigned red=t?t[0]:byteAt(v->rgb+i),green=t?t[512]:byteAt(v->rgb+i+512);
    unsigned blue=t?t[1024]:byteAt(v->rgb+i+1024);
    const u8 *mix=t18_sram+(v->blend-NR);
    if(y<=64 && mix[0]<=i&&i<mix[1]){
        red=(y*red+(64-y)*88)>>6;green=(y*green+(64-y)*81)>>6;
        blue=(y*blue+(64-y)*160)>>6;
    }
    return (u16)(((red&248)<<8)|((green&252)<<3)|(blue>>3));
}
typedef struct {u32 img,flags,base,pal,stride;int x,y,w,h;} Sprite;
static inline Sprite sprite(const u8 *item){
    Sprite s;
    s.img=word32(item);s.flags=word16(item+14);
    s.x=(int16_t)word16(item+4);s.y=(int16_t)word16(item+6);
    s.w=item[8];s.h=item[9];
    s.pal=word16(item+12);s.base=s.img+6+word16(item+16);
    s.stride=byteAt(s.img)>>(s.flags>>15?0:1);
    return s;
}
static inline unsigned sample(const Sprite *s,int x,int y){
    u32 f=s->flags;
    if(f&64){int k=x;x=y;y=k;}
    if(f&32)y=(s->h-1-y)&255;
    if(f&16)x=(s->w-1-x)&255;
    unsigned value;
    u32 p=s->base+y*s->stride;
    if(f&32768)value=byteAt(p+x);
    else if(!y&&x<5&&(f&3072)==3072)value=0;
    else value=byteAt(p+(x>>1))>>((x&1)*4)&15;
    if(f&8192){unsigned k=byteAt(s->img+2);value=k?(65535-value)%k:0;}
    return value;
}
static inline bool enabled(const Canvas *v,const u8 *p){
    return word32(p)&&(v->layout!=1||!(p[15]&64));
}
static void row(Canvas *v,unsigned y,unsigned start,unsigned end,u16 *dest){
    u16 line[128];
    u32 direct[4]={0};
    const u8 *entries=t18_sram+(v->list-NR);
    memset(line+start,0,(end-start+1)*2);
    for(unsigned i=0;i<*entries;i++){
        const u8 *p=entries+4+20*i;
        int dy=(int)y-(int16_t)word16(p+6);
        if(dy<0||dy>=p[9]||!enabled(v,p))continue;
        Sprite s=sprite(p);
        int first=(int)start>s.x?(int)start:s.x;
        int last=(int)end<s.x+s.w?(int)end:s.x+s.w-1;
        if(first>last)continue;
        if(s.flags&4096){
            for(int x=first;x<=last;x++){
                line[x]=dest[x];
                if(v->direct)direct[x>>5]|=1u<<(x&31);
            }
            continue;
        }
        if(!(s.flags&(8192|64|3072))){
            unsigned scan=s.flags&32?s.h-1-dy:dy;
            bool wide=s.flags&32768;
            u32 base=s.base+s.stride*scan;
            const u8 *src=map(base,wide?s.w:(s.w+1)/2);
            if(src){
                int step=(s.flags&16)?-1:1;
                int col=step<0?s.w-1-first+s.x:first-s.x;
                for(int x=first;x<=last;x++,col+=step){
                    unsigned pen=wide?src[col]:(src[col>>1]>>((col&1)*4))&15;
                    if(!pen)continue;
                    line[x]=pen+s.pal;
                    if(v->direct)direct[x>>5]&=~(1u<<(x&31));
                }
                continue;
            }
        }
        for(int x=first;x<=last;x++){
            unsigned pen=sample(&s,x-s.x,dy);
            if(pen){line[x]=pen+s.pal;if(v->direct)direct[x>>5]&=~(1u<<(x&31));}
        }
    }
    if(v->job==2){
        for(unsigned x=start;x<=end;x++)dest[x]=(direct[x>>5]>>(x&31))&1?(u16)~line[x]:line[x];
        return;
    }
    unsigned prev=65536;u16 ink=0;
    for(unsigned x=start;x<=end;x++){
        if((direct[x>>5]>>(x&31))&1)dest[x]=line[x];
        else{
            if(line[x]!=prev){prev=line[x];ink=colour(v,prev,y);}
            dest[x]=ink;
        }
    }
}
/* Model a native 16-bit pixel transfer at SYSCLK/2. This is a rendering
 * model, not a measured panel rate. Input, ROM timers and clocks never
 * select a different path. IRQs can preempt the transfer between lines. */
int nest_draw(tg18_t *m){
    Canvas *v=&m->v;
    u32 *r=m->cpu.r;
    if(v->job>=3)return 0;
    if(!v->job){
        if(r[0]>r[1]||r[1]>127||r[2]>r[3]||r[3]>127)return 0;
        if(exact(t18_sram+(v->fill-NR),488)!=v->signature ||
           exact(t18_sram+(v->pixel-NR),v->layout==1?304:636)!=v->pixel_crc ||
           (v->helper&&exact(t18_sram+(v->helper-NR),220)!=v->helper_crc) ||
           (r[15]==v->rawStore&&exact(t18_sram+(v->rawStore-NR),144)!=v->raw_crc)){
            v->fill=v->rawStore=0;v->search=0;return 0;
        }
        u32 address=t18_sram_rd(v->fb-NR,4);
        if((address&1)||!ram(address,32768))return 0;
        v->source=address;v->line=r[0];v->end=r[1];v->sp=r[13];v->lr=r[14];
        memcpy(v->call,r,16);v->job=r[15]==v->fill?1:2;
    }
    if(v->lr!=r[14]||v->sp!=r[13]||memcmp(v->call,r,16))return 0;
    unsigned w=r[3]-r[2]+1;
    u16 *out=(u16 *)(t18_sram+(v->source-NR));
    u16 *edge=out+128*v->line+r[3];
    u16 background=*edge;
    row(v,v->line,r[2],r[3],out+128*v->line);
    m->cpu.cycles+=(w*32+8)*m->scale;
    if(v->line<v->end)v->line++;
    else{
        /* Let the original firmware finish the last pixel and return.
         * This preserves its volatile registers, condition flags, scratch
         * space and Thumb interworking. The next CPU step resumes normally. */
        v->job+=2;
        *edge=background;
        r[0]=r[1];r[2]=r[3];
        m->cpu.cycles+=m->scale*nest_instruction(m);
    }
    return 1;
}
/* A scan, a save or an interrupt may land in the ROM epilogue. Only
 * release an RGB window once the original call has actually returned.
 * Indexed scratch data is never an image for the physical panel. */
void nest_finished(tg18_t *m){
    Canvas *v=&m->v;
    if(v->job==3){
        v->count++;v->sequence++;
        if(!v->pending)v->started=m->cpu.cycles;
        v->pending=true;v->invalid=0;v->changed=m->cpu.cycles;
        v->area+=(v->call[3]-v->call[2]+1)*(v->call[1]-v->call[0]+1);
    }else{
        v->invalid=1;v->pending=false;v->area=0;
    }
    v->job=0;
}
void nest_flip(tg18_t *m,u32 addr,u32 bytes){
    Canvas *v=&m->v;
    if(!m->window||v->job||bytes<32768||!ram(addr,32768))return;
    if(!v->fill){
        if(m->cpu.cycles>MASTER/10)m->window(m->user,addr,bytes);
        return;
    }
    if(!v->pending)return;
    /* A completed full window can go out on this scan. Only short
     * sequences of smaller windows need time to form one image. */
    bool full=v->call[0]==0&&v->call[1]==127&&v->call[2]==0&&v->call[3]==127;
    if(!full&&m->cpu.cycles-v->changed<MASTER/250&&m->cpu.cycles-v->started<MASTER/25)return;
    if(!m->window(m->user,addr,bytes))return;
    v->pending=false;v->area=0;
}
/* The selector can request the visible character from the current list
 * while the emulator task owns it. Never keep mapped sprite pointers. */
u32 t18_pet_flags;
char t18_pet_dbg[48];
int nest_pet(u8 *mask,u16 *col,int *box,int *total){
    if(!nest_live||!nest_live->v.fill||nest_live->v.job)return -1;
    const Canvas *v=&nest_live->v;
    const u8 *t=t18_sram+(v->list-NR);
    int n=*t,chosen=-1;
    Sprite body={0};
    t18_pet_flags=0;
    for(int j=0;j<n;j++){
        const u8 *p=t+4+20*j;
        if(!enabled(v,p))continue;
        Sprite z=sprite(p);
        if(!(z.flags&1024)||z.w<20||z.h<20||z.x>=128||z.y>=128||
           z.x+z.w<=0||z.y+z.h<=0)continue;
        if(chosen>=0&&(z.x>=body.x+body.w||z.x+z.w<=body.x||z.y>=body.y+body.h||z.y+z.h<=body.y))return -2;
        if(z.w*z.h>body.w*body.h){body=z;chosen=j;}
    }
    if(chosen<0)return 0;
    t18_pet_flags=body.flags;memset(mask,0,16384);
    for(int j=0;j<n;j++){
        const u8 *p=t+4+20*j;
        if(!enabled(v,p))continue;
        Sprite z=sprite(p);
        if(z.flags&4096)continue;
        int w=(z.x+z.w<body.x+body.w?z.x+z.w:body.x+body.w)-(z.x>body.x?z.x:body.x);
        int h=(z.y+z.h<body.y+body.h?z.y+z.h:body.y+body.h)-(z.y>body.y?z.y:body.y);
        if(w<=0||h<=0)continue;
        bool part=j==chosen||(z.flags&1024)||(2*w*h>=z.w*z.h&&z.w*z.h<body.w*body.h);
        if(!part&&j<chosen)continue;
        for(int y=0;y<z.h;y++)for(int x=0;x<z.w;x++){
            unsigned X=z.x+x,Y=z.y+y;
            if(X>=128||Y>=128)continue;
            unsigned k=Y*128+X,pen=sample(&z,x,y);
            if(!pen)continue;
            if(part){mask[k]=1;col[k]=colour(v,(u16)(z.pal+pen),127);}
            else if(mask[k])mask[k]=2;
        }
    }
    int visible=0;*total=0;box[0]=box[1]=128;box[2]=box[3]=-1;
    for(int k=0;k<16384;k++)if(mask[k]){
        (*total)++;if(mask[k]!=1)continue;
        visible++;
        int x=k%128,y=k/128;
        if(x<box[0])box[0]=x;
        if(x>box[2])box[2]=x;
        if(y<box[1])box[1]=y;
        if(y>box[3])box[3]=y;
    }
    return visible;
}
