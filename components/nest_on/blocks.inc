/* Verified Thumb spans. SRAM polling code is itself a read dependency. Check every live input, the full control state,
 * every SRAM read before overwrite, and the next device deadline.
 * All cached entries are data. The ROM stays read-only. */
typedef struct {
    u32 in[17],out[17],uses,sets,flags,port;
    bool gpio,repeat;
    u32 reads[40],values[40];
    u32 writes[16],data[16];
    u16 cycles,steps;
    u8 nr,nw,link;
    u16 hits;
} Block;
typedef struct {
    int limit,next;
    unsigned hand;
    bool dirty;
    u8 index[1024];
    u32 mark[1024];
    Block work,spin;
    Block slot[];
} Cache;
static Cache *cache;
static Block *trace;
static unsigned pos(const u32 *r){
    u32 pc=r[15];
    return ((pc ^ (r[14]*31) ^ (r[4]*7))*0x9e3779b1u)>>22;
}
void nest_cache_clear(void){
    tick.pc=mac.pc=scan_pc=0;
    trace=NULL;
    if(cache&&cache->dirty){
        cache->dirty=false;
        cache->next=0;cache->hand=0;cache->spin.repeat=false;
        memset(cache->index,0,sizeof cache->index);
        memset(cache->mark,0,sizeof cache->mark);
    }
}
void nest_cache_bind(void *buf,unsigned size){
    cache=NULL;
    if(buf && size>=sizeof(Cache)+8*sizeof(Block)){
        unsigned count=(size-sizeof(Cache))/sizeof(Block);
        cache=buf;cache->dirty=true;cache->limit=count<240?count:240;
    }
    nest_cache_clear();
}
static void dependency(u32 key,bool write,int width){
    Block *b=trace;
    key&=~3u;
    for(unsigned i=0;i<b->nw;i++)if(b->writes[i]==key)return;
    if(!write||width!=4){
        bool found=false;
        for(unsigned i=0;i<b->nr;i++)if(b->reads[i]==key){found=true;break;}
        if(!found){
            if(b->nr>=40){trace=NULL;return;}
            b->reads[b->nr]=key;b->values[b->nr++]=word32(t18_sram+key);
        }
    }
    if(write){
        if(b->nw>=16){trace=NULL;return;}
        b->writes[b->nw++]=key;
    }
}
/* Track register and flag inputs. An incoming value can be ignored only
 * if the block overwrites it before its first use. NZCV occupy separate
 * bits because many Thumb operations only update N and Z. */
static void operands(Block *b,unsigned op){
    u32 rd=0,wr=0;
    unsigned f=op>>11;
    u32 d=1u<<(op&7),s=1u<<((op>>3)&7),h=1u<<((op>>8)&7);
    const u32 flags=N|Z|C|V;
    switch(f){
    case 0:case 1:case 2:rd=s;wr=d|N|Z|((op>>6)?C:0);break;
    case 3:rd=s|((op&1024)?0:1u<<((op>>6)&7));wr=d|flags;break;
    case 4:wr=h|N|Z;break;
    case 5:rd=h;wr=flags;break;
    case 6:case 7:rd=h;wr=h|flags;break;
    case 8:
        if(op&1024){
            d<<=(op>>4)&8;s<<=(op>>3)&8;
            rd=s;
            switch(op>>8&3){
            case 0:rd|=d;wr=d;break;
            case 1:rd|=d;wr=flags;break;
            case 2:wr=d;break;
            }
        }else{
            unsigned kind=op>>6&15;
            rd=s|d;wr=d|N|Z;
            if(kind==5||kind==6){rd|=C;wr|=flags;}
            if(kind==9||kind==15)rd=s;
            if(kind==8)wr=N|Z;
            if(kind==9)wr|=flags;
            if(kind==10||kind==11)wr=flags;
            /* Register shifts may leave the carry unchanged. */
            if(kind==2||kind==3||kind==4||kind==7)rd|=C;
        }
        break;
    case 9:wr=h;break;
    case 10:case 11:
        rd=s|(1u<<((op>>6)&7));
        if((op>>9&7)<3)rd|=d;else wr=d;
        if(op==0x5cc3)rd|=1u<<3; /* link read observes the old destination */
        break;
    case 12:case 14:case 16:rd=s|d;break;
    case 13:case 15:case 17:rd=s;wr=d;break;
    case 18:rd=(1u<<13)|h;break;
    case 19:rd=1u<<13;wr=h;break;
    case 20:wr=h;break;
    case 21:rd=1u<<13;wr=h;break;
    case 22:case 23:
        rd=wr=1u<<13;
        if(op>>8!=176){
            if(f==22)rd|=(op&255)|((op&256)<<6);
            else wr|=(op&255)|((op&256)<<7);
        }
        break;
    case 24:case 25:
        rd=wr=h;
        if(f==24)rd|=op&255;else wr|=op&255;
        break;
    case 26:case 27:{
        static const u32 condition[]={Z,C,N,V,C|Z,N|V,N|V|Z,0};
        rd=condition[op>>9&7];break;}
    case 30:wr=1u<<14;break;
    case 31:rd=wr=1u<<14;break;
    }
    b->uses|=rd&~b->sets;
    b->sets|=wr;
}
static bool same(const arm7_t *a,const Block *b){
    if(a->r[15]!=b->in[15]||((a->cpsr^b->in[16])&b->flags))return false;
    for(u32 mask=b->uses&32767;mask;mask&=mask-1){
        unsigned i=__builtin_ctz(mask);
        if(a->r[i]!=b->in[i])return false;
    }
    return true;
}
static bool reuse(tg18_t *m,u64 end,Block *b){
    u32 dt=b->cycles*m->scale;
    if(m->cpu.cycles+dt>end || !same(&m->cpu,b))return false;
    if(b->gpio&&b->port!=nest_read(m,0xc0000040,4))return false;
    for(unsigned i=0;i<b->nr;i++)
        if(word32(t18_sram+b->reads[i])!=b->values[i])return false;
    for(unsigned i=0;i<b->nw;i++)
        memcpy(t18_sram+b->writes[i],b->data+i,4);
    for(u32 mask=b->sets&32767;mask;mask&=mask-1){
        unsigned i=__builtin_ctz(mask);
        m->cpu.r[i]=b->out[i];
    }
    m->cpu.r[15]=b->out[15];m->cpu.cpsr=b->out[16];
    m->cpu.cycles+=dt;
    if(b->repeat){
        u32 skipped=((u32)(end-m->cpu.cycles)/dt)*dt;
        m->cpu.cycles+=skipped;m->idle+=skipped;
    }
    if(b->hits<3)b->hits++;
    return true;
}
static bool record(tg18_t *m,u64 until,bool loop){
    Cache *c=cache;
    c->dirty=true;
    u32 pc=m->cpu.r[15],k=pos(m->cpu.r);
    Block *b;
    if(!loop){
        for(unsigned key=c->index[k];key;key=b->link){
            b=&c->slot[key-1];
            if(b->in[15]!=pc)continue;
            if(reuse(m,until,b))return true;
            if(m->cpu.cycles+b->cycles*m->scale>until)return false;
        }
        if(until-m->cpu.cycles<96*m->scale)return false;
        const u32 *r=m->cpu.r;
        u32 sig=pc^r[14]^r[4];
        if(c->mark[k]!=sig){c->mark[k]=sig;return false;}
    }
    b=&c->work;
    memcpy(b->in,&m->cpu,68);b->nr=b->nw=b->hits=b->steps=0;
    b->uses=b->sets=0;b->gpio=false;
    u64 begin=m->cpu.cycles;
    m->io=false;trace=b;
    do{
        u32 address=m->cpu.r[15];
        const u8 *code=map(address,2);
        if(!code)break;
        if(address-NR<T18_SRAM_SIZE){
            if(!loop)break;
            if(address==m->v.fill||address==m->v.rawStore||address==NR+0x47e8)break;
            dependency(address-NR,false,2);
            if(!trace)break;
        }
        operands(b,word16(code));
        single(m);
        b->steps++;
        if(m->io){trace=NULL;break;}
        u32 here=m->cpu.r[15];
        if(here==scan_pc||(loop&&here==pc)||((here-CART>=8388608)&&(here-NR>=T18_SRAM_SIZE)))break;
        if(!(m->cpu.cpsr&T)){
            const u8 *stub=map(here,4);
            if(here-CART>=8388608||!stub||word32(stub)!=0xe12fff1e||m->cpu.cycles>=until)break;
            b->uses|=(1u<<14)&~b->sets;
            single(m);b->steps++;
            here=m->cpu.r[15];
            if(!(m->cpu.cpsr&T)||(here-CART>=8388608&&here-NR>=T18_SRAM_SIZE))break;
        }
        if(!loop && b->steps>=12){
            unsigned other=c->index[pos(m->cpu.r)];
            if(other&&c->slot[other-1].hits>=1&&same(&m->cpu,&c->slot[other-1]))break;
        }
    }while(trace && b->steps<384 && b->nr<39 && b->nw<15 && m->cpu.cycles<until);
    bool valid=trace!=NULL;trace=NULL;
    if(!b->steps)return false;
    if(valid && b->steps>=(loop?2:16) && !m->io){
        b->flags=(b->uses&0xf0000000u)|~(b->sets&0xf0000000u);
        memcpy(b->out,&m->cpu,68);
        b->repeat=same(&m->cpu,b);
        for(unsigned i=0;b->repeat&&i<b->nr;i++)
            if(word32(t18_sram+b->reads[i])!=b->values[i])b->repeat=false;
        for(unsigned i=0;i<b->nw;i++)b->data[i]=word32(t18_sram+b->writes[i]);
        b->cycles=(m->cpu.cycles-begin)/m->scale;
        if(loop){
            if(b->repeat){
                c->spin=*b;
                if(until>m->cpu.cycles){
                    u32 dt=b->cycles*m->scale;
                    u32 skip=((u32)(until-m->cpu.cycles)/dt)*dt;
                    m->cpu.cycles+=skip;m->idle+=skip;
                }
            }else c->spin.repeat=false;
            return true;
        }
        unsigned j;
        if(c->next<c->limit)j=c->next++;
        else{
            /* Retain frequently reused spans across changing interrupt
             * offsets. Do not keep evicting the same collision set. */
            for(;;){
                j=c->hand++;
                if(c->hand==(unsigned)c->limit)c->hand=0;
                if(!c->slot[j].hits)break;
                c->slot[j].hits--;
            }
            u8 *link=c->index+pos(c->slot[j].in);
            while(*link!=j+1)link=&c->slot[*link-1].link;
            *link=c->slot[j].link;
        }
        b->link=c->index[k];c->index[k]=j+1;
        c->slot[j]=*b;
    }
    return true;
}
