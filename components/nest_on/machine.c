// SPDX-License-Identifier: GPL-3.0-or-later
/* Nest ON machine. The firmware PLL determines CPU cost. A single timeline
 * owns the counters, LCD DMA, UART and wakeup. No speed profiles. */
#include "nest.h"
#define NEVER UINT64_MAX
#define NOW (m->cpu.cycles)
#define D (m->d)
#define R(a) (*slot(m,(a)))
#define TIMER(i,b) R(0xc0020000u+32*(i)+(b))
static u32 *slot(tg18_t *m,u32 key){
    unsigned i=(key*2654435761u)>>24;
    for(unsigned n=0;n<256;n++,i=(i+1)&255){
        Register *s=&D.mm[i];
        if(s->key==key)return &s->word;
        if(s->key==1 && D.used<248){D.used++;s->key=key;return &s->word;}
    }
    static u32 sink;sink=0;return &sink;
}
static inline u64 minimum(u64 a,u64 b){return a<b?a:b;}
static void deadline(tg18_t *m){
    u64 e=minimum(D.adc,D.txevent);
    e=minimum(e,minimum(D.scan,D.half));
    for(int i=0;i<6;i++)e=minimum(e,D.timer[i].expiry);
    D.event=e;
}
static void signals(tg18_t *m){
    m->irqv=m->fiqv=0;
    if(R(0xd0100038)&1)return;
    u32 imask=R(0xd0100030),fmask=R(0xd0100034);
    for(u32 x=D.irq;x;x&=x-1){
        unsigned bit=__builtin_ctz(x);
        if(!(imask&(0x80000000u>>bit))){m->irqv=bit+1;break;}
    }
    for(unsigned i=0;i<4;i++)if((D.fiq&(1<<i))&&!(fmask&(8>>i))){m->fiqv=i+1;break;}
}
static void irq(tg18_t *m,unsigned id,bool on){
    if(!id)return;
    u32 bit=1u<<(id-1);
    if(!!(D.irq&bit)==on)return;
    D.irq^=bit;signals(m);
}
static void route(tg18_t *m,int i){
    static const int lines[]={8,10,17,25,0,0};
    bool active=(TIMER(i,0)&0xc000)==0xc000;
    bool fast=R(0xd00000a8)==(u32)i && !(R(0xd0100034)&4);
    if(fast){D.fiq=(D.fiq&~2u)|(active?2:0);signals(m);}
    irq(m,lines[i],!fast&&active);
}
static inline u32 frequency(tg18_t *m,u32 ctl){
    static const u16 fixed[]={0,0,32768,8192,4096,0,0,0};
    unsigned k=ctl&7;return k<2?(D.hz>>(k?8:1)):fixed[k];
}
static u32 value(tg18_t *m,int i){
    Counter *c=D.timer+i;
    u32 cfg=TIMER(i,0);
    if(!(cfg&8192))return c->count;
    u32 steps=((NOW-c->origin)*frequency(m,cfg))/MASTER;
    u32 n=c->count+steps;
    if(n<65536)return n;
    u32 reload=TIMER(i,8)&65535;
    return reload+(n-65536)%(65536-reload);
}
static void schedule(tg18_t *m,int i){
    Counter *c=&D.timer[i];u32 ctrl=TIMER(i,0);
    u32 hz=(ctrl&8192)?frequency(m,ctrl):0;
    c->expiry=hz?c->origin+((u64)(65536-(c->count&65535))*MASTER+hz-1)/hz:NEVER;
}
static void pll(tg18_t *m){
    u32 hz=12000000;
    if(R(0xd000001c)&0x8000){
        u32 mult=R(0xd000005c)&255;
        hz=(mult?mult:16)*6000000/(1+(R(0xd00000ac)&127));
        if(hz<1000000)hz=1000000;
        if(hz>MASTER)hz=MASTER;
    }
    if(D.hz==hz)return;
    for(int i=0;i<6;i++){D.timer[i].count=value(m,i);D.timer[i].origin=NOW;}
    D.hz=hz;m->scale=MASTER/hz;
    for(int i=0;i<6;i++)schedule(m,i);
    deadline(m);
}
u32 tg18_tone_hz(tg18_t *m){
    u32 ctrl=TIMER(4,0),period=65536-(TIMER(4,8)&65535);
    if(!D.on||!(ctrl&8192)||!(TIMER(4,4)&32768)||period<2)return 0;
    return frequency(m,ctrl)/period;
}
int tg18_backlight(tg18_t *m){
    return D.on && (TIMER(1,0)&8192) && (TIMER(1,4)&32768) &&
        (TIMER(1,12)&65535)>(TIMER(1,8)&65535);
}
static inline u64 ticks(tg18_t *m,u64 at){
    /* 32768 / 96 MHz, reduced for long-running sessions */
    return D.ticks+(at-D.epoch)*16/46875;
}
static u64 instant(tg18_t *m,u64 tick){
    return D.epoch+((tick-D.ticks)*46875+15)/16;
}
static u64 rtc(tg18_t *m){return (ticks(m,NOW)+D.offset)>>15;}
static u64 local(tg18_t *m){return (ticks(m,NOW)+D.time_offset)>>15;}
static void half(tg18_t *m){
    u64 t=ticks(m,NOW);
    D.half=instant(m,t+16384-((t+D.time_offset)&16383));
}
static u64 alarmAt(tg18_t *m,u64 second){
    u64 target=0;memcpy(&target,D.battery+32,6);
    u32 d=((target>>15)%86400+86400-second%86400)%86400;
    return second+(d?d:86400);
}
static void alarm(tg18_t *m){
    D.battery[64]|=6;
    if(!D.on)tg18_reset(m);
    irq(m,3,D.battery[80]&D.battery[64]);
}
static void clockEdge(tg18_t *m){
    u64 pos=ticks(m,D.half)+D.time_offset,s=pos>>15;
    u32 f=1;
    if(!(pos&16384)){
        f|=2;
        if(!(s%60))f|=4;
        if(!(s%3600))f|=8;
        if(!(s%86400))f|=16;
        if(((R(0xc0040050)|R(0xc0040058))&256) && (R(0xc0040010)&63)==s%60 &&
           (R(0xc0040014)&63)==s/60%60 && (R(0xc0040018)&31)==s/3600%24)f|=256;
    }
    R(0xc0040054)|=f;irq(m,1,R(0xc0040054)&R(0xc0040058));
    u64 t=rtc(m);
    if((D.battery[80]&6)&&D.previous&&t>=alarmAt(m,D.previous))alarm(m);
    D.previous=t;half(m);
}
static void bridge(tg18_t *m,u32 v){
    unsigned a=R(0xc0090004)&255;
    if(v&1){
        u8 data=R(0xc0090008);D.battery[a]=data;
        if(a>=16&&a<=21)D.latch[a-16]=data;
        if(a==21){
            u64 q=0;memcpy(&q,D.latch,6);D.offset=(i64)q-(i64)ticks(m,NOW);
            if(m->changed)m->changed(m);
        }
        if(a==64||a==80)irq(m,3,D.battery[64]&D.battery[80]);
    }else if(v&2){
        u8 data=D.battery[a];
        if(a>=48&&a<=53)data=(ticks(m,NOW)+D.offset)>>(8*(a-48));
        if(!a)data&=~16;
        R(0xc0090014)=data;
    }
}
void tg18_set_time(tg18_t *m,int y,int mo,int d,int h,int minute,int s){
    static const int month[]={0,31,59,90,120,151,181,212,243,273,304,334};
    if(mo<1||mo>12||y<2008||y>2400)return;
    int days=d+month[mo-1];
    for(int j=2008;j<=y;j++){
        if(j!=y)days+=365;
        if((j!=y||mo>2)&&!(j%4)&&(j%100||!(j%400)))days++;
    }
    i64 sec=days*86400LL+3600*h+minute*60+s;
    i64 stamp=sec*32768-(i64)ticks(m,NOW);
    if(m->calendar){
        u32 n=t18_sram_rd(m->calendar,4);
        if(n&&n<200000)t18_sram_wr(m->calendar,n+days-rtc(m)/86400,4);
    }
    D.previous=sec;
    if(D.on)D.time_offset+=stamp-D.offset;
    D.offset=stamp;
    if(!D.on && (D.battery[80]&6))alarm(m);
    half(m);deadline(m);
}

static void cs(tg18_t *m,bool on){
    Serial *f=&D.serial;
    if(on==!!f->selected)return;
    f->selected=on;
    if(on){f->index=0;return;}
    u32 op=f->command;
    if(op==6)f->write=1;
    if(op==4||op==1||op==2)f->write=0;
    if(op==171||op==185)f->suspended=op==185;
    if(f->write&&f->index>=4&&(op==32||op==82||op==216)){
        unsigned n=op==32?4096:op==82?32768:65536;
        t18_flash_erase((f->address&0x7fffff)&-n,n);
        f->write=0;D.dirty=1;
    }
    if(op==96||op==199)f->write=0;
}
static u8 serial(tg18_t *m,u8 b){
    Serial *f=&D.serial;
    if(!f->selected)return 255;
    u32 pos=f->index++;
    if(!pos){f->command=b;f->address=0;return 255;}
    switch(f->command){
    case 159:return ((const u8[]){200,64,23})[(pos-1)%3];
    case 144:case 171:return pos<4?255:((pos&1)||f->command==171?22:200);
    case 5:return f->status|(f->write?2:0);
    case 53:return f->extra;
    case 1:if(pos==1)f->status=b&252;if(pos==2)f->extra=b;break;
    case 2:case 3:case 11:case 32:case 82:case 216:
        if(pos<4){f->address=(f->address<<8)|b;break;}
        if(f->command==11&&pos==4)break;
        if(f->command==3||f->command==11)return t18_flash_rd(f->address++&0x7fffff);
        if(f->command==2&&f->write){
            t18_flash_prog(f->address&0x7fffff,b);D.dirty=1;
            f->address=(f->address&~255u)|((f->address+1)&255);
        }
    }
    return 255;
}
static u64 byteTime(tg18_t *m){
    u32 d=R(0xc006000c);return d<16?MASTER/960:(u64)d*10*m->scale;
}
int tg18_ir_rx_enabled(tg18_t *m){
    u16 ctl=R(0xc0060008);
    return D.on&&(ctl&8192)&&(ctl!=0xb060||R(0xc006000c)!=208);
}
static u32 uart(tg18_t *m){
    u32 cfg=R(0xc0060008);
    bool peer=tg18_link_ir_fast();
    if((cfg&8192)&&tg18_link_ir_avail()){
        while(D.in-D.out<16 && (peer||D.rx<=NOW)){
            u8 x;if(!tg18_link_ir_in(&x))break;
            D.fifo[D.in++&63]=x;D.rx=NOW+byteTime(m);
        }
    }
    u64 tick=byteTime(m),delay=D.tx>NOW?D.tx-NOW:0;
    bool full=peer?tg18_link_ir_tx_room()<16:delay>15*tick;
    u32 v=D.in==D.out?16:((cfg&0x8000)?0x8000:0);
    v|=full?32:0x4000;
    if(!delay||peer)v|=192;
    D.txevent=(!peer&&delay&&(cfg&0x4000))?(full?D.tx-15*tick:D.tx):NEVER;
    irq(m,14,v&cfg&0xc000);deadline(m);
    return v;
}
static void dma(tg18_t *m,u32 key){
    if(m->dma)return;
    m->dma=true;
    u32 f=R(key),src=R(key+4),dst=R(key+8),count=R(key+12)&0xffffff;
    unsigned n=1u<<(f>>12&3);if(n>4)n=4;
    bool input=src==0xc015000c,output=dst==0xc0150008;
    if(input||output){
        u32 start=R(0xc0150014);
        cs(m,true);serial(m,R(0xc0150010));
        for(int j=16;j>=0;j-=8)serial(m,start>>j);
        if(D.serial.command==11)serial(m,0);
    }
    for(;count;--count){
        u32 word=0;
        if(input){for(unsigned j=0;j<n;j++)word|=(u32)serial(m,255)<<(8*j);}
        else word=nest_read(m,src,n);
        if(output){for(unsigned j=0;j<n;j++)serial(m,word>>(8*j));}
        else nest_write(m,dst,word,n);
        if((src>>29)!=6)src+=n;
        if((dst>>29)!=6)dst+=n;
    }
    if(input||output)cs(m,false);
    R(key)&=~1u;R(0xd03001fc)|=1u<<((key>>6)&3);
    irq(m,24,true);m->dma=false;
}
u32 nest_read(tg18_t *m,u32 a,int n){
    if(a-NR<T18_SRAM_SIZE)return t18_sram_rd(a-NR,n);
    if(a-CART<8388608){
        u32 x=0;
        for(int j=0;j<n;j++)x|=(u32)t18_flash_rd(a+j)<<(8*j);
        return x;
    }
    if(m->query){m->io=true;return 0;}
    if((a>>29)!=6)return 0;
    u32 k=a&~3u,v=R(k);
    Radio *r=&m->radio;
    if(!m->probing)m->io=true;
    if(k==0xc0060000||k==0xc0060010||k==0xc0080010||k==0xc0040000||k==0xc0040004||k==0xc0040008||(k-0xc0020000<192&&(k&31)==16))m->io=true;
    if(k-0xc0020000<192&&(k&31)==16)v=value(m,(k>>5)&7);
    switch(k){
    case 0xc0000020:v=(v&~224u)|((D.buttons&7)<<5);break;
    case 0xc0040000:v=local(m)%60;break;
    case 0xc0040004:v=local(m)/60%60;break;
    case 0xc0040008:v=local(m)/3600%24;break;
    case 0xc004005c:case 0xd0000064:v=0;break;
    case 0xc0060000:uart(m);v=D.out==D.in?0:D.fifo[D.out++&63];uart(m);break;
    case 0xc0060010:v=(v&3840)|uart(m);break;
    case 0xc008000c:v=(v&~7u)|(r->rx>7?7:r->rx);break;
    case 0xc0080010:v=0;if(r->rx){v=r->fifo[0];--r->rx;memmove(r->fifo,r->fifo+1,r->rx);}break;
    case 0xc0080014:v=(v&~4u)|(r->rx?4:0);break;
    case 0xc0090010:v=1;break;
    case 0xc0150004:v&=~8u;break;
    case 0xc015000c:v=D.serial.reply;break;
    case 0xd000003c:v=1+((R(0xd000001c)>>15)&1);break;
    case 0xd0100028:v=m->irqv;break;
    case 0xd010002c:v=m->fiqv;break;
    }
    v>>=8*(a&(4-n));
    return n==4?v:n==2?v&65535:v&255;
}
void nest_write(tg18_t *m,u32 a,u32 x,int n){
    if(a-NR<T18_SRAM_SIZE){t18_sram_wr(a-NR,x,n);return;}
    if(m->query){m->io=true;return;}
    if((a>>29)!=6)return;
    m->io=true;
    u32 k=a&~3u,*p=slot(m,k),before=*p;
    unsigned shift=8*(a&(4-n));
    u32 bits=(n==4?~0u:n==2?65535:255)<<shift;
    u32 v=(before&~bits)|((x<<shift)&bits);
    if(k-0xc0020000u<192){
        int i=k>>5&7;Counter *c=D.timer+i;
        switch(k&31){
        case 0:
            c->count=(!(before&8192)&&(v&8192))?TIMER(i,8)&65535:value(m,i);
            c->origin=NOW;*p=(v&~32768u)|(before&~v&32768);route(m,i);break;
        case 8:
            *p=v;if(!(TIMER(i,0)&8192))c->count=v&65535;return;
        case 16:c->count=v&65535;c->origin=NOW;*p=v;break;
        default:*p=v;return;
        }
        schedule(m,i);deadline(m);return;
    }
    *p=v;
    switch(k){
    case 0xd0100030:case 0xd0100034:case 0xd0100038:signals(m);break;
    case 0xd00000a8:for(int i=0;i<6;i++)route(m,i);break;
    case 0xd0000078:if(!(v&1)){D.on=0;m->irqv=m->fiqv=0;}break;
    case 0xd000001c:case 0xd000005c:case 0xd00000ac:pll(m);break;
    case 0xc0060000:
        tg18_link_ir_out(v);D.sent++;
        D.tx=(D.tx>NOW?D.tx:NOW)+byteTime(m);uart(m);break;
    case 0xc0060008:if(v&8192)tg18_link_ir_arm();uart(m);break;
    case 0xc0080008:{
        u8 data=nest_spi(m,v);
        if(m->radio.rx<8)m->radio.fifo[m->radio.rx++]=data;
        break;}
    case 0xc0000064:nest_select(m,!(v&4096));break;
    case 0xc009000c:bridge(m,v);*p=0;break;
    case 0xc0040000:case 0xc0040004:case 0xc0040008:{
        int scale=k==0xc0040000?1:k==0xc0040004?60:3600,limit=scale==3600?24:60;
        i64 diff=(int)(v%limit)-(int)(local(m)/scale%limit);
        D.time_offset+=diff*scale*32768;
        half(m);deadline(m);break;}
    case 0xc0040054:case 0xc0040058:
        if(k==0xc0040054)*p=before&~x;
        irq(m,1,R(0xc0040054)&R(0xc0040058));break;
    case 0xc00c0004:
        *p&=~0x8030u;
        if((v&16384)&&!(before&16384)){D.adc=NOW+1920;deadline(m);}
        irq(m,29,false);break;
    case 0xd050018c:case 0xd0500188:
        if(k==0xd050018c)*p=before&~x;
        irq(m,27,R(0xd050018c)&R(0xd0500188));break;
    case 0xd0500140:
        if((v&240)==128)D.lcd[0]=R(0xd050016c);
        break;
    case 0xc0150000:cs(m,v&64);break;
    case 0xc0150008:D.serial.reply=serial(m,x);break;
    case 0xd0300000:case 0xd0300040:case 0xd0300080:case 0xd03000c0:if(v&1)dma(m,k);break;
    case 0xd03001fc:*p=before&~x;irq(m,24,*p&15);break;
    }
}
static void due(tg18_t *m){
    for(int i=0;i<6;i++){
        Counter *c=D.timer+i;
        if(c->expiry>NOW)continue;
        u32 ctl=TIMER(i,0),rate=frequency(m,ctl);
        c->origin=c->expiry;c->count=TIMER(i,8)&65535;
        TIMER(i,0)=ctl|32768;
        route(m,i);
        if(rate&&(ctl&8192)){
            u32 dt=((u64)(65536-c->count)*MASTER+rate-1)/rate;
            c->expiry+=dt;
        }else c->expiry=NEVER;
    }
    if(D.half<=NOW)clockEdge(m);
    if(D.adc<=NOW){
        D.adc=NEVER;
        R(0xc00c0008)=D.sample;
        R(0xc00c0004)=(R(0xc00c0004)&~0x4030u)|0x8080;
        irq(m,29,R(0xc00c0004)&64);
    }
    if(D.txevent<=NOW)uart(m);
    if(D.scan<=NOW){
        D.scan+=D.period;D.frames++;
        if((R(0xd0500140)&241)==209){
            u32 addr=R(0xd050033c);
            u32 size=2*((R(0xd0500144)&1023)+1)*((R(0xd0500154)&1023)+1);
            nest_flip(m,addr,size);
            R(0xd050018c)|=0x2040;irq(m,27,R(0xd0500188)&R(0xd050018c));
        }
    }
    deadline(m);
}
void tg18_reset(tg18_t *m){
    nest_cache_clear();
    u64 now=NOW;
    memset(&m->cpu,0,sizeof m->cpu);NOW=now;
    memset(t18_sram,0,T18_SRAM_SIZE);
    m->v=(Canvas){0};m->watch_pc=0;m->probe_step=0;
    m->irqv=m->fiqv=D.irq=D.fiq=0;
    D.used=0;
    for(int i=0;i<256;i++)D.mm[i]=(Register){1,0};
    for(int i=0;i<6;i++)D.timer[i]=(Counter){now,0,0,NEVER};
    D.txevent=D.adc=NEVER;D.tx=D.rx=0;D.in=D.out=0;
    /* Reset the SPI parser without clearing its nonvolatile fields. */
    u8 nvram[16];memcpy(nvram,m->radio.nvram,sizeof nvram);
    m->radio=(Radio){0};memcpy(m->radio.nvram,nvram,sizeof nvram);
    D.sample=0x7800;D.time_offset=0;
    D.serial=(Serial){0};
    D.base=MASTER;D.hz=12000000;m->scale=8;
    memset(D.lcd,0,sizeof D.lcd);
    D.period=MASTER/60;D.scan=now+D.period;
    D.on=1;D.boots++;D.pwm=now;
    m->cpu.r[15]=CART+72;m->cpu.cpsr=211;
    half(m);deadline(m);
}
void tg18_init(tg18_t *m){
    memset(m,0,sizeof *m);
    m->radio.nvram[0]=m->radio.nvram[1]=m->radio.nvram[8]=m->radio.nvram[9]=255;
    for(u32 p=CART;p<CART+131068;p+=4){
        const u8 *w=map(p,8);
        if(w&&word32(w)==0xc0040000u){
            u32 base=word32(w+4);
            if(base-NR>=32768&&base-NR<65536&&!(base&3)){m->calendar=base-NR+44;break;}
        }
    }
    D.offset=3654LL*86400*32768;
    tg18_reset(m);
}
/* Only lcd[0] is an active command in this controller. Keep a versioned,
 * optional row cursor in the unused panel command scratch space. SRAM is
 * restored by the caller after the device payload, so resolve it lazily. */
static void resume_window(tg18_t *m){
    u8 *q=D.lcd+1;
    Canvas *v=&m->v;
    nest_detect(m);
    if(!memcmp(q,"N60R",4)){
        q[0]=0;
        if(!v->fill)return;
        v->invalid=q[18]!=0;v->pending=q[19]!=0;
        if(q[4]==0)return;
        if(q[4]>4 || (!(q[4]&1) && !v->rawStore) || q[5]<q[6] || q[5]>q[7] ||
           q[7]>=128 || q[8]>q[9] || q[9]>=128)return;
        u32 src=t18_sram_rd(v->fb-NR,4);
        if((src&1)||src-NR>T18_SRAM_SIZE-32768)return;
        v->job=q[4];v->line=q[5];v->end=q[7];v->source=src;
        for(unsigned i=0;i<4;i++)v->call[i]=q[i+6];
        v->sp=word32(q+10);v->lr=word32(q+14);
    }else if(v->fill)v->pending=true;
}
void tg18_run_us(tg18_t *m,u32 us,int keys){
    if(m->v.search==NEVER){m->v.search=0;resume_window(m);}
    D.buttons=keys;
    m->goal+=(u64)us*96;
    if(tg18_link_ir_avail()&&D.on)uart(m);
    while(NOW<m->goal){
        if(!D.on){
            if(keys){tg18_reset(m);continue;}
            u64 sleep=m->goal;
            if(D.battery[80]&6){
                u64 seconds=alarmAt(m,rtc(m));
                u64 wake=instant(m,(seconds<<15)-D.offset);
                if(wake<=m->goal){
                    m->idle+=wake-NOW;NOW=wake;D.previous=seconds;alarm(m);continue;
                }
            }
            m->idle+=sleep-NOW;NOW=sleep;break;
        }
        if(!m->v.fill && NOW>=m->v.search)nest_detect(m);
        if(D.event<=NOW){due(m);continue;}
        nest_execute(m,minimum(D.event,m->goal));
    }
    if(D.on && D.event<=NOW)due(m);
}
/* Byte layout shared with existing v1 cartridges. The device payload
 * begins at byte 4 mod 8. Do not serialize padding or host pointers. */
_Static_assert(sizeof(arm7_t)==200 && offsetof(Devices,phase)==2776,"TG18 snapshot layout");
int tg18_save_state(tg18_t *m,u8 *out,u32 n){
    if(n<2988)return -1;
    const u32 sig[]={0x54313853,1,2776};
    memcpy(out,sig,12);memcpy(out+12,&m->cpu,200);
    memset(out+212,0,4);
    memcpy(out+216,&D.base,8);
    memcpy(out+224,(u8*)&D+16,2764);
    u8 *q=out+208+offsetof(Devices,lcd)+1;
    const Canvas *v=&m->v;
    memcpy(q,"N60R",4);q[4]=v->job;q[5]=v->job?v->line:0;
    for(unsigned i=0;i<4;i++)q[6+i]=v->job?v->call[i]:0;
    if(v->job){memcpy(q+10,&v->sp,4);memcpy(q+14,&v->lr,4);}
    else memset(q+10,0,8);
    q[18]=!!v->invalid;
    q[19]=v->pending || (v->fill && !v->job && !v->invalid);
    u32 delta=NOW>=m->goal&&NOW-m->goal<40000?NOW-m->goal:0;
    memcpy(q+20,&delta,4);
    return 2988;
}
int tg18_load_state(tg18_t *m,const u8 *data,u32 n){
    if(n!=2988||word32(data)!=0x54313853||word32(data+4)!=1||word32(data+8)!=2776)return -1;
    if(word32(data+216)!=MASTER||word32(data+220)<1000000||word32(data+220)>MASTER)return -1;
    memcpy(&m->cpu,data+12,200);
    memcpy(&D.base,data+216,8);
    memcpy((u8*)&D+16,data+224,2764);
    if(D.period<96000||D.period>MASTER||D.used>256 || D.epoch>NOW || D.in-D.out>64)return -1;
    for(int i=0;i<6;i++)if(D.timer[i].count>65535)return -1;
    nest_cache_clear();
    m->v=(Canvas){.search=NEVER};m->goal=NOW;m->scale=MASTER/D.hz;
    const u8 *q=D.lcd+1;
    if(!memcmp(q,"N60R",4)&&word32(q+20)<40000&&NOW>=word32(q+20))m->goal-=word32(q+20);
    m->watch_pc=0;m->probe_step=0;signals(m);deadline(m);
    return 0;
}
