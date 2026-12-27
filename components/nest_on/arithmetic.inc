// SPDX-License-Identifier: GPL-3.0-or-later
/* Common ARM and Thumb sequences. Check the complete instruction shapes,
 * resolve calls and data references from the current image, and retire
 * only whole iterations. The interpreter handles boundaries, unusual
 * aliasing, unaligned data and all accesses outside plain memory. */
static u32 linked_target(u32 pc,u32 op){
    return pc+8+((i32)(op<<8)>>6);
}
static bool multiply_shape(u32 pc,const u8 *code){
    static const u32 body[]={
        0xe59f1034,0xe590e0a8,0xe0030e91,0xe59fc02c,0xe59010ac,0xe021319c,
        0xe0832c9e,0xe2922001,0xe0813003,0xe2a33000,0xe58020a8,0xe58030ac,
        0xe3c30102,0xe8bd4010,0xe12fff1e
    };
    if(word32(code)!=0xe92d4010||code[7]!=0xeb||memcmp(code+8,body,sizeof body))return false;
    u32 sub=linked_target(pc+4,word32(code+4));
    const u8 *p=map(sub,16);
    if(sub-CART>=8388608||!p||word32(p)!=0xe59f3004||word32(p+4)!=0xe5930000||
       word32(p+8)!=0xe12fff1e)return false;
    u32 cell=word32(p+12)-NR;
    if((cell&3)||cell>T18_SRAM_SIZE-4)return false;
    mac.cell=cell;mac.low=word32(code+72);mac.high=word32(code+68);mac.pc=pc;
    return true;
}
static bool multiply_add(tg18_t *m,u32 pc,u64 limit){
    /* PUSH, BL, 3-instruction pointer load, 15 arithmetic/return
     * instructions. Preserve the stack stores, carry and scratch values. */
    u32 *r=m->cpu.r;
    if(limit-m->cpu.cycles<53*m->scale)return false;
    const u8 *code;
    if(pc!=mac.pc&&(!(code=map(pc,76))||!multiply_shape(pc,code)))return false;
    u32 stack=r[13]-8-NR;
    if((stack&3)||stack>T18_SRAM_SIZE-8||mac.cell-stack<8)return false;
    u32 pos=word32(t18_sram+mac.cell)+168-NR;
    if((pos&3)||pos>T18_SRAM_SIZE-8||stack-pos<8||pos-stack<8)return false;
    memcpy(t18_sram+stack,r+4,4);
    memcpy(t18_sram+stack+4,r+14,4);
    u32 x=word32(t18_sram+pos),y=word32(t18_sram+pos+4);
    u64 product=(u64)x*mac.low;
    r[1]=x*mac.high+y*mac.low;
    r[2]=sum(&m->cpu,(u32)product,1,0,true);
    r[3]=r[1]+(u32)(product>>32)+(r[2]==0);
    memcpy(t18_sram+pos,r+2,8);
    r[0]=r[3]&0x7fffffff;r[12]=mac.low;
    exchange(&m->cpu,r[14]);
    m->cpu.cycles+=53*m->scale;
    return true;
}
static bool clock_shape(u32 pc){
    const u8 *code=map(pc,36);
    if(!code||pc-CART>=8388608||word32(code)!=0xe92d4010||code[7]!=0xeb||
       word32(code+8)!=0xe59f3010||word32(code+12)!=0xe5934000||
       code[19]!=0xeb||word32(code+20)!=0xe1a00004||word32(code+24)!=0xe8bd4010||
       word32(code+28)!=0xe12fff1e)return false;
    u32 entry=linked_target(pc+4,word32(code+4));
    if(entry-CART>=8388608||linked_target(pc+16,word32(code+16))!=entry+32)return false;
    static const u32 lock[]={
        0xe10f0000,0xe38010c0,0xe121f001,0xe10f1000,0xe20110c0,
        0xe35100c0,0x1afffff8,0xe12fff1e,0xe121f000,0xe12fff1e
    };
    const u8 *p=map(entry,sizeof lock);
    if(!p||memcmp(p,lock,sizeof lock))return false;
    u32 cell=word32(code+32)-NR;
    if((cell&3)||cell>T18_SRAM_SIZE-4)return false;
    tick.cell=cell;tick.pc=pc;
    return true;
}
static bool wait_counter(tg18_t *m,u32 pc,u64 end){
    /* The body masks interrupts for one aligned counter load. An
     * interrupt, DMA, timer or host step can change it at the deadline.
     * The back edge takes 47 cycles and the fallthrough takes 45. */
    static const u32 wait_ops[]={0xe1a0e00f,0xe12fff16,0xe0400004,0xe1500005,0x3afffffa};
    arm7_t *a=&m->cpu;
    u32 *r=a->r,stack=r[13]-8-NR;
    if(end-a->cycles<47*m->scale||(a->cpsr&31)==16||m->irqv||m->fiqv||
       (stack&3)||stack>T18_SRAM_SIZE-8||pc-NR>T18_SRAM_SIZE-20||
       memcmp(t18_sram+(pc-NR),wait_ops,sizeof wait_ops))return false;
    if((r[6]&3)||r[6]-CART>=8388608||(tick.pc!=r[6]&&!clock_shape(r[6])))return false;
    if(tick.cell-stack<8||(stack<pc-NR+20&&pc-NR<stack+8))return false;
    r[14]=pc+8;
    memcpy(t18_sram+stack,r+4,4);
    memcpy(t18_sram+stack+4,r+14,4);
    r[3]=NR+tick.cell;r[1]=192;
    r[0]=word32(t18_sram+tick.cell)-r[4];
    sum(a,r[0],~r[5],1,true);
    if(r[0]>=r[5]){
        r[15]+=20;a->cycles+=45*m->scale;
    }else{
        u32 step=47*m->scale;
        u32 count=(u32)(end-a->cycles)/step;
        m->idle+=(count-1)*step;
        a->cycles+=count*step;
    }
    return true;
}
/* A ROM search through two 4-bit indices per byte. Finish before
 * the first match or a deadline. The guest handles all exits. */
static bool scan_shape(u32 pc){
    static const u16 ops[]={
        0x3101,0x0409,0x1409,0x42b9,0xdae4,0x1858,0x1940,0x7980,
        0x0016,0x4006,0x42a6,0xd0d1,0x0900,0x42a0,0xd1f0
    };
    const u8 *p=map(pc,sizeof ops);
    return p&&pc-CART<8388608&&!memcmp(p,ops,sizeof ops);
}
static bool scan_pair(tg18_t *m,u64 end){
    u32 *r=m->cpu.r;
    if(r[7]>32767||r[1]>=r[7]||r[2]!=15)return false;
    u32 stride=19*m->scale,n=(u32)(end-m->cpu.cycles)/stride;
    if(n>r[7]-r[1]-1)n=r[7]-r[1]-1;
    if(!n)return false;
    const u8 *p=map(r[3]+r[5]+7+r[1],n);
    if(!p)return false;
    unsigned i=0;
    while(i<n&&(p[i]&15)!=r[4]&&(p[i]>>4)!=r[4])i++;
    if(!i)return false;
    r[1]+=i;r[0]=p[i-1]>>4;r[6]=p[i-1]&15;
    sum(&m->cpu,r[0],~r[4],1,true);
    m->cpu.cycles+=stride*i;
    return true;
}
/* Compare successful read-back bytes in groups. A mismatching byte,
 * the tail and the return value always go through the original code. */
static bool compare_bytes(tg18_t *m,u32 pc,u64 end){
    static const u32 test_ops[]={
        0xe1530000,0x0a000008,0xe0d3e0d1,0xe1f1c0d1,0xe15e000c,0x0afffff9
    };
    u32 *r=m->cpu.r;
    const u8 *code=map(pc,sizeof test_ops);
    if(!code||memcmp(code,test_ops,sizeof test_ops))return false;
    u32 step=12*m->scale;
    u32 n=(u32)(end-m->cpu.cycles)/step;
    if(n>r[0]-r[3])n=r[0]-r[3];
    if(!n)return false;
    const u8 *a=map(r[3],n),*b=map(r[1]+1,n);
    if(!a||!b||memcmp(a,b,n))return false;
    r[3]+=n;r[1]+=n;r[14]=r[12]=(u32)(int8_t)a[n-1];
    m->cpu.cpsr=(m->cpu.cpsr&0x0fffffff)|Z|C;
    m->cpu.cycles+=n*step;
    return true;
}
/* Check inactive timer channels in a single pass. Stop at the first
 * pending channel so the guest IRQ routine services it normally. */
static bool timer_scan(tg18_t *m,u32 pc,u64 end){
    static const u32 head[]={0xebffffb9,0xe2844001,0xe3540006,0x0a000007,
        0xe20400ff,0xe5d53078,0xe3530000,0x0afffff7};
    static const u32 body[]={0xe92d4070,0xe1a04280,0xe2844103,0xe2844802,
        0xe5943000,0xe2033903,0xe3530903,0x13a00000,0x0a000001,0xe8bd4070,0xe12fff1e};
    u32 *r=m->cpu.r;
    u32 sp=r[13]-16-NR,flag=r[5]+120-NR,off=pc-NR;
    if(off<276||off>T18_SRAM_SIZE-sizeof head||r[4]>=6||r[4]!=r[0]||
       sp>T18_SRAM_SIZE-16||(sp&3)||flag>=T18_SRAM_SIZE||flag-sp<16||
       (sp<off+sizeof head&&off-276<sp+16)||t18_sram[flag]||
       memcmp(t18_sram+off,head,sizeof head)||
       memcmp(t18_sram+off-276,body,sizeof body))return false;
    bool moved=false;
    do{
        u32 i=r[4],dt=(i==5?33:39)*m->scale;
        if(m->cpu.cycles+dt>end)break;
        u32 ctrl=nest_read(m,0xc0020000+32*i,4)&0xc000;
        if(ctrl==0xc000)break;
        r[14]=pc+4;
        memcpy(t18_sram+sp,r+4,12);
        memcpy(t18_sram+sp+12,r+14,4);
        r[4]++;
        r[0]=i==5?0:i+1;
        r[3]=i==5?ctrl:0;
        m->cpu.cpsr=(m->cpu.cpsr&0x0fffffff)|Z|C;
        m->cpu.cycles+=dt;moved=true;
        if(i==5){r[15]=pc+48;break;}
    }while(1);
    return moved;
}
