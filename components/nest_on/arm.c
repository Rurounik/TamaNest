// SPDX-License-Identifier: GPL-3.0-or-later
/* Nest ON. Direct ARMv4T execution. The address of the current instruction
 * is distinct from the architectural PC read by the instruction. */
#include "nest.h"

#define N (1u<<31)
#define Z (1u<<30)
#define C (1u<<29)
#define V (1u<<28)
#define T 32u
#define BIT(x,i) (((x)>>(i))&1u)
#define INLINE static inline __attribute__((always_inline))
u8 *t18_sram;
const u8 *t18_fblk[128];

u32 nest_link_read(u32 pc,u32 op,const u32 *r,u32 byte);

static inline void single(tg18_t *);
static struct {u32 pc,cell,low,high;} mac;
static struct {u32 pc,cell;} tick;
static u32 scan_pc;
static bool scan_shape(u32 pc);
#include "blocks.inc"
INLINE u32 rotate(u32 a,unsigned k){return (a>>(k&31))|(a<<((-k)&31));}
INLINE u32 load(tg18_t *m,u32 a,int n){
    u32 p=a&-(u32)n;
    const u8 *s=map(p,n);
    if(!s){
        u32 value=nest_read(m,p,n);
        /* Only the passive four-byte GPIO input latch is repeatable.
         * Re-read it before every reuse. Other device accesses stop it. */
        if(trace&&p==0xc0000040&&n==4){
            trace->port=value;trace->gpio=true;m->io=false;
        }
        return value;
    }
    if(trace&&p-NR<T18_SRAM_SIZE)dependency(p-NR,false,n);
    if(n==1)return *s;
    if(n==2)return word16(s);
    return rotate(word32(s),8*(a&3));
}
static void track(tg18_t *m,u32 a);
INLINE void put(tg18_t *m,u32 a,u32 v,int n){
    u32 p=(a&-(u32)n)-NR;
    if(p>=T18_SRAM_SIZE){nest_write(m,a,v,n);return;}
    if(__builtin_expect(m->probing,0)){track(m,p&~3u);if(m->query&&m->io)return;}
    if(trace)dependency(p,true,n);
    if(n==1)t18_sram[p]=v;
    else if(n==2){u16 x=v;memcpy(t18_sram+p,&x,2);}
    else memcpy(t18_sram+p,&v,4);
}
static void status(arm7_t *a,u32 value){
    static const u8 bank[32]={[17]=1,[18]=2,[19]=3,[23]=4,[27]=5};
    int f=bank[a->cpsr&31],g=bank[value&31];
    if(f!=g){
        u32 *out=f>1?a->pair[f-2]:f?a->fast+5:a->bank_usr+5;
        u32 *in=g>1?a->pair[g-2]:g?a->fast+5:a->bank_usr+5;
        memcpy(out,a->r+13,8);
        memcpy(a->r+13,in,8);
        if(f==1||g==1){
            memcpy(f==1?a->fast:a->bank_usr,a->r+8,20);
            memcpy(a->r+8,g==1?a->fast:a->bank_usr,20);
        }
        if(f)a->saved[f-1]=a->spsr;
        a->spsr=g?a->saved[g-1]:0;
    }
    a->cpsr=value;
}
static int trap(arm7_t *a,u32 vector,u32 resume){
    trace=NULL;
    u32 old=a->cpsr,mode=vector==28?17:vector==24?18:vector==8?19:27;
    status(a,(old&~63u)|mode|128|(mode==17?64:0));
    a->spsr=old; a->r[14]=resume; a->r[15]=CART+12+vector;
    return 3;
}
INLINE void exchange(arm7_t *a,u32 v){
    a->cpsr=(a->cpsr&~T)|((v&1)<<5);
    a->r[15]=v&((v&1)?~1u:~3u);
}
INLINE int test(u32 f,int c){
    /* one bit for each NZCV combination */
    static const u16 yes[]={0xf0f0,0x0f0f,0xcccc,0x3333,0xff00,0x00ff,0xaaaa,0x5555,
        0x0c0c,0xf3f3,0xaa55,0x55aa,0x0a05,0xf5fa,0xffff,0};
    return (yes[c]>>(f>>28))&1;
}
INLINE u32 nz(u32 v){return (v&N)|(!v?Z:0);}
INLINE u32 logic(arm7_t *a,u32 v){a->cpsr=(a->cpsr&~(N|Z))|nz(v);return v;}
INLINE u32 sum(arm7_t *a,u32 x,u32 y,unsigned ci,bool set){
    u32 r=x+y+ci;
    if(set){
        u32 carry=(r<x||(ci&&r==x))?C:0;
        u32 ov=((x^r)&(y^r)&N)>>3;
        a->cpsr=(a->cpsr&0x0fffffff)|nz(r)|carry|ov;
    }
    return r;
}
INLINE u32 shift(u32 v,int how,unsigned n,bool reg,u32 *carry){
    if(!n){
        if(reg||how==0)return v;
        if(how==3){u32 z=(*carry<<2)|(v>>1);*carry=(v&1)<<29;return z;}
        n=32;
    }
    if(how==3){v=rotate(v,n);*carry=(v&N)>>2;return v;}
    if(how==2 && n>32)n=32;
    *carry=n>32?0:BIT(v,how?n-1:32-n)<<29;
    if(how==2)return (i32)v>>(n>=32?31:n);
    if(n>=32)return 0;
    return how?v>>n:v<<n;
}
static int multi(tg18_t *m,u32 reg,u32 bits,bool read,bool up,bool pre,bool wb,bool restore){
    arm7_t *a=&m->cpu;u32 *r=a->r;
    u32 n=__builtin_popcount(bits);
    if(!bits){bits=32768;n=16;}
    u32 base=r[reg],after=up?base+n*4:base-n*4;
    u32 pos=((up?base:after)&~3u)+((up==pre)?4:0);
    u32 original=a->cpsr;
    bool alt=restore&&(!read||!(bits&32768));
    if(alt)status(a,(original&~31u)|16);
    for(u32 scan=bits;scan;scan&=scan-1,pos+=4){
        int k=__builtin_ctz(scan);
        if(read)r[k]=load(m,pos,4);
        else put(m,pos,k==15?r[15]+8:r[k],4);
    }
    if(alt)status(a,original);
    if(wb&&(!read||!(bits&(1u<<reg))))r[reg]=after;
    if(read&&(bits&32768)){
        if(restore)status(a,a->spsr);
        r[15]&=(a->cpsr&T)?~1u:~3u;
    }
    return n+2;
}

static int thumb(tg18_t *m,u32 pc,u32 op){
    arm7_t *a=&m->cpu;u32 *r=a->r;
    unsigned d=op&7,s=(op>>3)&7,b=(op>>6)&7,h=(op>>8)&7;
    unsigned immediate=op&255,f=op>>11;
    u32 x=r[d],y=r[s],carry=a->cpsr&C,adr;
    r[15]=pc+2;
    switch(f){
    case 0:case 1:case 2:
        r[d]=logic(a,shift(y,f,op>>6&31,false,&carry));
        a->cpsr=(a->cpsr&~C)|carry;return 1;
    case 3:
        x=(op&1024)?b:r[b];
        r[d]=(op&512)?sum(a,y,~x,1,true):sum(a,y,x,0,true);return 1;
    case 4:r[h]=logic(a,immediate);return 1;
    case 5:sum(a,r[h],~immediate,1,true);return 1;
    case 6:
        if(!scan_pc&&op==0x3101&&r[2]==15&&scan_shape(pc))scan_pc=pc;
        r[h]=sum(a,r[h],immediate,0,true);return 1;
    case 7:r[h]=sum(a,r[h],~immediate,1,true);return 1;
    case 8:
        if(op&1024){
            d|=(op>>4)&8;s|=(op>>3)&8;
            y=s==15?pc+4:r[s]; x=d==15?pc+4:r[d];
            switch(h){
            case 4:y+=x;break;
            case 5:sum(a,x,~y,1,true);return 1;
            case 7:exchange(a,y);return 3;
            }
            r[d]=d==15?(y&~1u):y;return d==15?3:1;
        }
        switch(op>>6&15){
        case 0:r[d]=logic(a,x&y);break;
        case 1:r[d]=logic(a,x^y);break;
        case 2:case 3:case 4:case 7:
            r[d]=logic(a,shift(x,(b==7?3:b-2),y&255,true,&carry));
            a->cpsr=(a->cpsr&~C)|carry;return 2;
        case 5:r[d]=sum(a,x,y,carry>>29,true);break;
        case 6:r[d]=sum(a,x,~y,carry>>29,true);break;
        case 8:logic(a,x&y);break;
        case 9:r[d]=sum(a,0,~y,1,true);break;
        case 10:sum(a,x,~y,1,true);break;
        case 11:sum(a,x,y,0,true);break;
        case 12:r[d]=logic(a,x|y);break;
        case 13:r[d]=logic(a,x*y);return 3;
        case 14:r[d]=logic(a,x&~y);break;
        case 15:r[d]=logic(a,~y);break;
        }
        return 1;
    case 9:r[h]=load(m,((pc+4)&~3u)+4*immediate,4);return 3;
    case 10:case 11:{
        u32 k=op>>9&7;
        adr=y+r[b];
        if(k<3){put(m,adr,x,4>>k);return 2;}
        if(k==3)r[d]=(int8_t)load(m,adr,1);
        else if(k==7)r[d]=(int16_t)load(m,adr,2);
        else {
            u32 value=load(m,adr,4>>(k-4));
            if(op==0x5cc3 && r[3]==251 && !value){trace=NULL;m->io=true;value=nest_link_read(pc,op,r,value);}
            r[d]=value;
        }
        return 3;}
    case 12:case 13:case 14:case 15:case 16:case 17:{
        int width=f<14?4:f<16?1:2;
        adr=y+((op>>6)&31)*width;
        if(!(f&1)){put(m,adr,x,width);return 2;}
        u32 data=load(m,adr,width);
        if(op==0x7843 && pc==0xf8008d0eu){trace=NULL;m->io=true;data=nest_link_read(pc,op,r,data);}
        r[d]=data;return 3;}
    case 18:put(m,r[13]+4*immediate,r[h],4);return 2;
    case 19:r[h]=load(m,r[13]+4*immediate,4);return 3;
    case 20:case 21:r[h]=((op&2048)?r[13]:((pc+4)&~3u))+4*immediate;return 1;
    case 22:case 23:
        if((op>>8)==176){r[13]+=(op&128)?-4u*(op&127):4u*(op&127);return 1;}
        if((op&1536)==1024)return multi(m,13,immediate|((op&256)?(f==23?32768:16384):0),f==23,f==23,f==22,true,false);
        break;
    case 24:case 25:return multi(m,h,immediate,f==25,true,false,true,false);
    case 26:case 27:
        if((op>>8)==223)return trap(a,8,pc+2);
        if(!test(a->cpsr,op>>8&15))return 1;
        r[15]=pc+4+(int8_t)immediate*2;return 3;
    case 28:r[15]=pc+4+((i32)(op<<21)>>20);return 3;
    case 30:r[14]=pc+4+((i32)(op<<21)>>9);return 1;
    case 31:r[15]=r[14]+((op&2047)<<1);r[14]=pc+3;return 3;
    }
    m->code_faults++;return trap(a,4,pc+2);
}
static int arm(tg18_t *m,u32 pc,u32 w){
    arm7_t *a=&m->cpu; u32 *r=a->r;
    r[15]=pc+4;
    if(!test(a->cpsr,w>>28))return 1;
    unsigned kind=w>>25&7,d=w>>12&15,n=w>>16&15,s=w>>8&15,z=w&15;
    u32 x=n==15?pc+8:r[n],y=z==15?pc+8:r[z],carry=a->cpsr&C;
    bool l=BIT(w,20),wb=BIT(w,21),b=BIT(w,22),up=BIT(w,23),pre=BIT(w,24);
    if(kind==5){
        if(pre)r[14]=pc+4;
        r[15]=pc+8+((i32)(w<<8)>>6);return 3;
    }
    if(kind==4)return multi(m,n,w&65535,l,up,pre,wb,b);
    if(kind>=6){
        if(kind==7&&pre)return trap(a,8,pc+4);
        m->code_faults++;return trap(a,4,pc+4);
    }
    if((w&0x0ffffff0)==0x012fff10){exchange(a,y);return 3;}
    if(!kind && (w&0xf0)==0x90){
        if(pre){
            u32 val=load(m,x,b?1:4);
            put(m,x,y,b?1:4); r[d]=val;return 4;
        }
        if(up){
            u64 p=b?(u64)((i64)(i32)y*(i32)r[s]):(u64)y*r[s];
            if(wb)p+=((u64)r[n]<<32)|r[d];
            r[n]=p>>32;r[d]=p;
            if(l)a->cpsr=(a->cpsr&~(N|Z))|(p?(r[n]&N):Z);
            return 4;
        }
        r[n]=y*r[s]+(wb?r[d]:0);if(l)logic(a,r[n]);return 3;
    }
    if(kind>=2||(!kind&&(w&0x90)==0x90)){
        u32 step=w&4095;
        unsigned fmt=0;
        if(kind==3)step=shift(y,w>>5&3,w>>7&31,false,&carry);
        else if(!kind){fmt=w>>5&3;step=b?((w>>4&240)|z):y;}
        u32 next=up?x+step:x-step,address=pre?next:x;
        int width=fmt?(fmt==2?1:2):(b?1:4);
        if(l){
            u32 v=load(m,address,width);
            if(fmt==2)v=(int8_t)v;
            if(fmt==3)v=(int16_t)v;
            r[d]=d==15?(v&~3u):v;
        }else put(m,address,d==15?pc+12:r[d],width);
        if((!pre||wb)&&(!l||n!=d))r[n]=next;
        return l?(d==15?5:3):2;
    }
    unsigned cmd=w>>21&15;
    if((w&0x0fbf0fff)==0x010f0000){r[d]=b?a->spsr:a->cpsr;return 1;}
    int cycles=1;
    if(kind==1){
        y=rotate(w&255,2*s);
        if(s)carry=(y&N)>>2;
    }else{
        bool variable=w&16;
        if(variable){cycles++;if(z==15)y+=4;if(n==15)x+=4;}
        y=shift(y,w>>5&3,variable?r[s]&255:w>>7&31,variable,&carry);
    }
    if((w&0x0db0f000)==0x0120f000){
        u32 mask=0;
        for(int i=0;i<4;i++)if(BIT(n,i))mask|=255u<<(8*i);
        if(b)a->spsr=(a->spsr&~mask)|(y&mask);
        else {
            if((a->cpsr&31)==16)mask&=0xff000000u;
            status(a,(a->cpsr&~mask)|(y&mask));
        }
        return cycles;
    }
    u32 v;
    bool write=(cmd&12)!=8;
    switch(cmd){
    case 0:case 8:v=x&y;break;
    case 1:case 9:v=x^y;break;
    case 2:case 10:v=sum(a,x,~y,1,l);break;
    case 3:v=sum(a,y,~x,1,l);break;
    case 4:case 11:v=sum(a,x,y,0,l);break;
    case 5:v=sum(a,x,y,BIT(a->cpsr,29),l);break;
    case 6:v=sum(a,x,~y,BIT(a->cpsr,29),l);break;
    case 7:v=sum(a,y,~x,BIT(a->cpsr,29),l);break;
    case 12:v=x|y;break;
    case 13:v=y;break;
    case 14:v=x&~y;break;
    default:v=~y;
    }
    if(l && (cmd<2||cmd==8||cmd==9||cmd>=12))a->cpsr=(a->cpsr&~(N|Z|C))|nz(v)|carry;
    if(write){
        if(d==15){if(l)status(a,a->spsr);v&=(a->cpsr&T)?~1u:~3u;cycles+=2;}
        r[d]=v;
    }
    return cycles;
}

/* Check a candidate polling loop by observing a complete round. Never skip
 * a peripheral access or an interrupt. Stores must have undone themselves.
 * Only single-owner CPU code can enter this path. */
typedef struct {u32 address,old;} Undo;
static Undo undo[64];
static unsigned used;
static void track(tg18_t *m,u32 p){
    for(unsigned i=0;i<used;i++)if(p==undo[i].address)return;
    if(used==64){m->io=true;return;}
    undo[used++]=(Undo){p,word32(t18_sram+p)};
}
int nest_instruction(tg18_t *m){
    u32 p=m->cpu.r[15];
    bool th=m->cpu.cpsr&T;
    const u8 *code=map(p,th?2:4);
    if(!code){trace=NULL;m->code_faults++;return trap(&m->cpu,12,p+4);}
    return th?thumb(m,p,word16(code)):arm(m,p,word32(code));
}
int nest_query(tg18_t *m,u32 fn){
    arm7_t save=m->cpu;
    u32 faults=m->code_faults;bool io=m->io;
    int result=-1;
    used=0;m->probing=m->query=true;m->io=false;
    m->cpu.r[15]=fn&~1u;m->cpu.cpsr|=T;m->cpu.r[14]=0xfc000001;
    for(int i=0;i<4000 && !m->io;i++){
        nest_instruction(m);
        if(m->cpu.r[15]==0xfc000000u){result=(int)m->cpu.r[0];break;}
    }
    for(unsigned i=0;i<used;i++)memcpy(t18_sram+undo[i].address,&undo[i].old,4);
    m->cpu=save;m->code_faults=faults;m->io=io;
    m->probing=m->query=false;return result;
}
#ifdef NEST_PROFILE
void nest_profile(u32 pc,unsigned n);
#endif
static inline void single(tg18_t *m){
    unsigned scale=m->scale;
#ifdef NEST_PROFILE
    u32 pc=m->cpu.r[15];
#endif
    int n=nest_instruction(m);
    m->cpu.cycles+=scale*n;
#ifdef NEST_PROFILE
    nest_profile(pc,n);
#endif
}
static bool poll_loop(tg18_t *m,u64 until){
    arm7_t *a=&m->cpu;
    arm7_t before=*a;
    used=0;m->io=false;m->probing=true;
    unsigned n=0;
    do{
        single(m);
        if(m->io||a->cycles>=until||++n>420||a->r[15]==NR+0x47e8||(a->r[15]==m->v.fill||a->r[15]==m->v.rawStore) || ((a->cpsr^before.cpsr)&223))break;
    }while(before.r[15]!=a->r[15] || memcmp(a,&before,72));
    m->probing=false;
    if(m->io||a->cycles>=until||((a->cpsr^before.cpsr)&223)||memcmp(a,&before,offsetof(arm7_t,cycles)))return false;
    for(unsigned k=0;k<used;k++)if(word32(t18_sram+undo[k].address)!=undo[k].old)return false;
    u32 span=a->cycles-before.cycles;
    if(!span)return false;
    u32 nskip=((u32)(until-a->cycles)/span)*span;
    a->cycles+=nskip;m->idle+=nskip;m->watch_pc=a->r[15];
    return true;
}
/* Common ARM forward copy. Only fold complete, non-final iterations
 * that fit before the next IRQ or host deadline. Execute the last one
 * on the CPU. Never fold MMIO, overlapping buffers or code writes. */
static bool forward_copy(tg18_t *m, u32 pc, u64 limit){
    const u8 *op=map(pc,16);
    if(!op || word32(op)!=0xe5f13001 || word32(op+4)!=0xe4c03001 ||
       word32(op+8)!=0xe1500002 || word32(op+12)!=0x1afffffb)return false;
    u32 *r=m->cpu.r;
    u32 dst=r[0],src=r[1]+1,remaining=r[2]-dst;
    if(remaining<3||remaining>T18_SRAM_SIZE||dst-NR>T18_SRAM_SIZE-remaining)return false;
    if((src-dst<remaining)||(dst-src<remaining)||
       (pc-NR<T18_SRAM_SIZE && dst<pc+16 && pc<dst+remaining))return false;
    u32 stride=9*m->scale;
    u32 n=(u32)(limit-m->cpu.cycles)/stride;
    if(n>=remaining)n=remaining-1;
    if(src-CART<8388608 && n>65536-(src&65535))n=65536-(src&65535);
    if(n<2)return false;
    const u8 *p=map(src,n);
    if(!p)return false;
    memcpy(t18_sram+(dst-NR),p,n);
    r[3]=p[n-1];
    r[0]+=n;r[1]+=n;
    sum(&m->cpu,r[0],~r[2],1,true);
    m->cpu.cycles+=n*stride;
    return true;
}

#include "arithmetic.inc"
#include "storage.inc"

void nest_execute(tg18_t *m,u64 until){
    arm7_t *a=&m->cpu;
#ifndef NEST_REFERENCE
    u64 next=a->cycles+(m->watch_pc?6000:2000),ram_probe=a->cycles+800;
    bool follow=false;
    bool tried=false;
#endif
    while(a->cycles<until && a->cycles<m->d.event && m->d.on){
        if(m->v.job>=3 && a->r[15]==(m->v.lr&~1u) && a->r[13]==m->v.sp)
            nest_finished(m);
        if(m->fiqv && !(a->cpsr&64))trap(a,28,a->r[15]+4);
        else if(m->irqv && !(a->cpsr&128))trap(a,24,a->r[15]+4);
        u32 p=a->r[15];
        if(__builtin_expect((p==m->v.fill||p==m->v.rawStore) && p && (a->cpsr&T),0) && nest_draw(m))continue;
#ifndef NEST_SERIAL_REFERENCE
#ifndef NEST_PAGE_REFERENCE
        if(__builtin_expect(p==NR+0x4764,0)&&page_edge(m,until<m->d.event?until:m->d.event))continue;
#endif
        if(__builtin_expect(p==NR+0x47e8,0)&&program_words(m,until<m->d.event?until:m->d.event))continue;
#endif
#ifndef NEST_REFERENCE
        if(m->v.job>=3){single(m);continue;}
        if(!(a->cpsr&T)){
            u64 limit=until<m->d.event?until:m->d.event;
            if(p-NR<=T18_SRAM_SIZE-4){
                u32 op=word32(t18_sram+(p-NR));
                if(op==0xebffffb9 && timer_scan(m,p,limit))continue;
                if(op==0xe5f13001 && forward_copy(m,p,limit))continue;
                if(op==0xe1a0e00f && wait_counter(m,p,limit))continue;
            }else if(p-CART<8388608){
                const u8 *q=map(p,4);
                if(q && word32(q)==0xe1530000 && compare_bytes(m,p,limit))continue;
                if(q && word32(q)==0xe92d4010 && multiply_add(m,p,limit)){
                    m->probe_step=a->cycles+MASTER/800;follow=true;continue;
                }
            }
        }
        if(p==scan_pc&&p&&(a->cpsr&T)&&scan_pair(m,until<m->d.event?until:m->d.event))continue;
        if((a->cpsr&(T|192))==T&&!m->irqv&&!m->fiqv&&(a->cpsr&31)!=18&&(a->cpsr&31)!=17){
            u64 end=until<m->d.event?until:m->d.event;
            if(!tried&&p==m->watch_pc&&cache && p){
                if(cache->spin.repeat&&reuse(m,end,&cache->spin)){
                    tried=true;continue;
                }
                if(end-a->cycles>1200){
                    record(m,end,true);
                    if(!cache->spin.repeat||!same(a,&cache->spin))m->watch_pc=0;
                    tried=true;continue;
                }
            }
            if(!tried&&(p==m->watch_pc||(a->cycles>=next&&a->cycles>=m->probe_step)||
               (p-NR<T18_SRAM_SIZE&&a->cycles>=ram_probe))){
                bool known=p==m->watch_pc;
                tried=poll_loop(m,end);
                if(known&&!tried)m->watch_pc=0;
                next=ram_probe=a->cycles+48000;
                continue;
            }
            if(cache&&p-CART<8388608){
                unsigned hash=pos(a->r);
                unsigned tag=cache->index[hash];
                if((tag||follow||((p>>1)&15)==0)&&record(m,end,false)){
                    follow=true;continue;
                }
            }
        }
        follow=false;
#endif
        single(m);
    }
}
