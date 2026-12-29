// SPDX-License-Identifier: GPL-3.0-or-later
// Linux host. Use the same compiler options as digivice_r74.cpp.
#include "digivice.cpp"
#include "digivice_test_rom.h"
#include <cassert>
#include <random>

int main(int argc,char **argv) {
    assert(argc==2);
    const char *why;
    U id=test_fingerprint(argv[1]);
    static FastMemory scratch;
    auto d=dv_open_fast(argv[1],id,&why,&scratch,sizeof(scratch));
    auto ref=dv_open(argv[1],id,&why);
    assert(d && ref && d->accelerated());
    auto &a=*d->cpu.m_core,&b=*ref->cpu.m_core;
    const auto &op=d->draw;
    std::mt19937 rng(770);
    assert(op.row_copy[0] && op.row_copy[1]);
    assert(d->model!=DV_25 || op.frame_word);
    for(U ip:{op.row_copy[0],op.row_copy[1],op.frame_word,op.second_step,
              d->model==DV_25?0x41378u:d->model==DV_D3?0x1a1e5u:0u}) {
        if(!ip)continue;
        U executed=0,declined=0;
        for(int i=0;i<900;i++) {
            constexpr U bp=0x2400;
            H *mem=d->ram,*p=mem+bp+(d->word(ip)&63);
            for(U j=0;j<70;j++)mem[bp+j]=H(rng());
            for(U j=0;j<256;j++)mem[0x400+j]=H(rng());
            U *r=a.m_r;
            for(U j=1;j<5;j++)r[j]=H(rng());
            r[0]=bp-1;r[5]=bp;r[6]=(rng()&0xffc0)|(ip>>16);r[7]=H(ip);
            a.m_sb=rng()&15;
            U budget=1+rng()%800;
            U pos=rng();
            d->put_pair(p+4,pos);
            d->put_pair(p+6,i%7?1+rng()%32:0);
            U src=i%4==1?0x18130:i%4==2?0x705c:0x410;
            d->put_pair(p,src-pos);
            d->put_pair(p+2,(i%5?0x413:bp+2)-pos);
            bool row=ip==op.row_copy[0] || ip==op.row_copy[1];
            if(ip==op.frame_word) {
                p=mem+bp;
                d->put_pair(p+72,0x4b0);
                d->put_pair(mem+0x4bc,pos);
                d->put_pair(p+3,(i%2?0x410:0x18014)-pos);
                budget=50;
            } else if(ip==op.second_step) {
                p=mem+bp;
                d->put_pair(p,i%2?1+(rng()%30000):rng()>>1);
                d->put_pair(p+12,rng()>>1);
            } else if(!row) {
                assert(d->word(ip)==0xc55a);
                budget=5;
            }
            *ref->state=*d->state;
            memcpy(ref->ram,d->ram,2*RAM);
            d->pc=ref->pc=ip;b=a;
            U used=0;
            if(row)used=d->native_bp(ip,r[6],d->word(ip),budget);
            else if(ip==op.second_step) {
                U flags=r[6];
                used=d->ark_root_step(r,mem,flags,a.m_sb,budget,ip);
                if(used) {
                    r[6]=(flags&0xffc0)|(ip>>16);r[7]=H(ip+27);a.m_icount=94;d->pc=ip+26;
                }
            } else used=budget-d->local_run(budget);
            assert(used<=budget);
            if(row && (i%4==2 || i%5==0 || i%7==0 || budget<33))assert(!used);
            if(used)++executed;else ++declined;
            for(U j=0;j<used;j++) {
                ref->pc=ref->cpu.pc();
                H word=ref->read16(ref->pc);
                ref->cpu.add_lpc(1);b.m_icount=100;ref->cpu.execute_one(word);
            }
            if(d->pc!=ref->pc || memcmp(&a,&b,sizeof a) || memcmp(d->ram,ref->ram,2*RAM) ||
               memcmp(ref->state,d->state,sizeof(*ref->state)) ||
               memcmp(ref->dirty,d->dirty,d->state->sectors*BLOCK)) {
                fprintf(stderr,"%x trial %d used %u PC %x %x sb %x %x cost %d %d\n",ip,i,used,d->pc,ref->pc,a.m_sb,b.m_sb,a.m_icount,b.m_icount);
                for(int j=0;j<8;j++)fprintf(stderr,"r%d %x/%x ",j,a.m_r[j],b.m_r[j]);
                fprintf(stderr,"\n");
                for(int j=0;j<RAM;j++)if(d->ram[j]!=ref->ram[j])fprintf(stderr,"m%x %x/%x ",j,d->ram[j],ref->ram[j]);
                return 1;
            }
        }
        assert(executed);
        printf("%05x checked %u, fallback %u\n",ip,executed,declined);
    }

    auto bp=0x2380u;
    d->cpu.m_core->m_r[5]=bp;
    d->cpu.m_core->m_r[6]=d->hw.poll>>16;
    d->cpu.m_core->m_r[7]=H(d->hw.poll);
    d->ram[bp]=d->ram[0]=0;d->ram[bp+5]=200;
    d->reg(0x7a00)|=0x2000;
    assert(!dv_prefetch(d,0));
    d->wait=true;
    assert(!dv_prefetch(d,4000));
    d->pace.contact=true;assert(!dv_prefetch(d,0));d->pace.contact=false;
    d->ram[bp+5]=50;assert(!dv_prefetch(d,0));d->ram[bp+5]=200;
    d->warm_peak=31000;assert(!dv_prefetch(d,0));d->warm_peak=0;
    assert(dv_prefetch(d,1));
    assert(!dv_prefetch(d,0));
    while(++d->pace.periods<200 && dv_prefetch(d,0)){}
    assert(d->warm_count && d->warm_count<200 && !d->reads && !d->io_error);
    for(unsigned j=0;j<d->warm_count;j++) {
        U address=d->directory->slots[j].address;
        assert(address>=PINNED && address+PAGE<=DV_BYTES);
        assert(!memcmp(d->page(address),ref->page(address),PAGE));
    }
    assert(!d->reads && d->warm_count==ref->reads);
    printf("Spare-time page reads verified: %u\n",d->warm_count);
    dv_close(d);dv_close(ref);
}
