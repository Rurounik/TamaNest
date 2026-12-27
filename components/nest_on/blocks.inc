/* ROM-only Thumb spans. A match requires all 16 registers, full
 * CPSR, every SRAM word read before its first overwrite, and enough time
 * before the next device deadline. Any MMIO, exception or flash write
 * ends the recording. No executable memory or ROM rewriting. */
typedef struct {
    u32 in[17],out[17];
    u32 reads[40],values[40];
    u32 writes[16],data[16];
    u16 cycles,steps;
    u8 nr,nw;
    u16 hits;
} Block;
typedef struct {
    int limit,next;
    bool dirty;
    u8 index[1024];
    u32 mark[1024];
    Block work;
    Block slot[];
} Cache;
static Cache *cache;
static Block *trace;
static unsigned pos(const u32 *r){
    u32 pc=r[15];
    return ((pc ^ (r[14]*31) ^ (r[4]*7) ^ (r[1]*17))*0x9e3779b1u)>>22;
}
void nest_cache_clear(void){
    trace=NULL;
    if(cache&&cache->dirty){
        cache->dirty=false;
        cache->next=0;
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
static bool reuse(tg18_t *m,u64 end,Block *b){
    u32 dt=b->cycles*m->scale;
    if(m->cpu.cycles+dt>end || memcmp(&m->cpu,b->in,68))return false;
    for(unsigned i=0;i<b->nr;i++)
        if(word32(t18_sram+b->reads[i])!=b->values[i])return false;
    for(unsigned i=0;i<b->nw;i++)
        memcpy(t18_sram+b->writes[i],b->data+i,4);
    memcpy(&m->cpu,b->out,68);m->cpu.cycles+=dt;
    if(b->hits<256)b->hits++;
    return true;
}
static bool record(tg18_t *m,u64 until){
    Cache *c=cache;
    c->dirty=true;
    u32 pc=m->cpu.r[15],k=pos(m->cpu.r);
    unsigned key=c->index[k];
    Block *b=key?&c->slot[key-1]:NULL;
    if(b&&reuse(m,until,b))return true;
    if(until-m->cpu.cycles<96*m->scale)return false;
    const u32 *r=m->cpu.r;
    u32 sig=pc^r[0]^(r[2]*37u)^(r[3]*43u)^(r[12]*521u)^m->cpu.cpsr;
    if(c->mark[k]!=sig){c->mark[k]=sig;return false;}
    if(b&&m->cpu.cycles+b->cycles*m->scale>until)return false;
    b=&c->work;
    memcpy(b->in,&m->cpu,68);b->nr=b->nw=b->hits=b->steps=0;
    u64 begin=m->cpu.cycles;
    m->io=false;trace=b;
    do{
        single(m);
        b->steps++;
        if(m->io){trace=NULL;break;}
        u32 here=m->cpu.r[15];
        if(here-CART>=8388608 || !(m->cpu.cpsr&T))break;
        if(b->steps>=12){
            unsigned other=c->index[pos(m->cpu.r)];
            if(other&&c->slot[other-1].hits>=1&&c->slot[other-1].in[15]==here&&!memcmp(c->slot[other-1].in,&m->cpu,68))break;
        }
    }while(trace && b->steps<384 && b->nr<39 && b->nw<15 && m->cpu.cycles<until);
    bool valid=trace!=NULL;trace=NULL;
    if(valid && b->steps>=16 && !m->io){
        memcpy(b->out,&m->cpu,68);
        for(unsigned i=0;i<b->nw;i++)b->data[i]=word32(t18_sram+b->writes[i]);
        b->cycles=(m->cpu.cycles-begin)/m->scale;
        if(!key){
            int j=c->next;
            if(c->next>=c->limit){
                j=(int)(k%c->limit);
                for(unsigned a=0;a<5;a++){
                    int other=(int)((k+13*a)%c->limit);
                    if(c->slot[other].hits<c->slot[j].hits)j=other;
                    c->slot[other].hits>>=1;
                }
                c->index[pos(c->slot[j].in)]=0;
            }else c->next++;
            key=j+1;
            c->index[k]=key;
        }
        c->slot[key-1]=*b;
    }
    return true;
}

