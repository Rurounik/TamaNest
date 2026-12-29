// SPDX-License-Identifier: GPL-3.0-or-later
// g++ -std=c++20 -O2 -Wno-subobject-linkage -Icomponents/dmc -Icomponents/dmc/compat tests/digivice_r51.cpp components/dmc/isa/unsp_amalgam.cpp -o /tmp/dvr51
// /tmp/dvr51 your-digivice.bin
// Compare the accelerated path at each boundary with the single-step CPU.
#include "digivice.cpp"
#include "digivice_test_rom.h"
#include <cassert>
#include <random>
int main(int argc,char **argv) {
    assert(argc==2);
    const char *why=nullptr;
    U id=test_fingerprint(argv[1]);
    auto d=dv_open(argv[1],id,&why),ref=dv_open(argv[1],id,&why);
    assert(d && ref);
    auto &a=*d->cpu.m_core,&b=*ref->cpu.m_core;
    auto &op=d->draw;
    std::mt19937 rng(5100);
    const U optional=~0u;
    for(U ip:{op.fifo,op.bright[0],op.bright[1],d->model==DV_ARK?optional:op.bright[2],
              d->model==DV_ARK?optional:op.bright[3],op.effect_cell,op.parent,
              op.append,op.factors,op.coord,op.indices[0],op.indices[1]}) {
        if(ip==optional)continue;
        if(!ip){assert(d->model!=DV_ARK);continue;}
        const bool fifo=ip==op.fifo;
        assert(ip && (fifo || op.has_bp(ip)));
        U checked=0,refused=0;
        for(U trial=0;trial<12000;trial++) {
            const U bp=0x2100;
            H *p=d->ram+bp,*mem=d->ram;
            for(int j=-60;j<68;j++)p[j]=rng();
            for(int j=0x180;j<0x300;j++)mem[j]=rng();
            U *r=a.m_r;
            for(int j=1;j<=4;j++)r[j]=H(rng());
            r[0]=bp-1;r[5]=bp;
            r[6]=(rng()&0xffc0)|(ip>>16);r[7]=H(ip);
            a.m_sb=rng()&15;a.m_pri=rng()&15;a.m_enable_irq=rng()&1;
            a.m_irq=fifo;
            d->audio_sp=fifo?bp+12:0;
            U budget=1+rng()%144;
            bool reject=false;
            if(fifo) {
                r[14]=1+rng()%8;r[15]=(rng()&0xff9f)|0x40;
                r[2]=(trial%2?0x87e:0x9be)-r[14];
                mem[0x706]=0;mem[0x9be]=rng();
                for(U j=0;j<r[14];j++)mem[r[2]+j]=rng();
                if(trial%17==0){mem[0x706]=1;reject=true;}
                if(trial%17==1){r[15]|=0x20;reject=true;}
                if(trial%17==2){r[2]=RAM-1;reject=true;}
                if(trial%17==3){d->audio_sp=0;reject=true;}
                if(trial%17==4){a.m_irq=0;reject=true;}
                if(trial%17==5){r[14]=9;reject=true;}
            } else if(ip==op.bright[0] || ip==op.bright[1] || ip==op.bright[2] || ip==op.bright[3]) {
                U src=(trial%2?0x15d55b:0x10b00)+(rng()%64);
                if(trial%11==0)src=0x15d7fe;
                d->put_pair(p+6,src);p[8]=0x180;p[9]=0;
                p[10]=rng()%33;p[11]=p[32]=p[16]=p[48]=rng()%33;
                budget=1+rng()%2500;
                if(trial%17==0){p[8]=bp+1;reject=true;}
                if(trial%17==1){p[9]=1;reject=true;}
                if(trial%17==2){p[11]=p[32]=p[16]=p[48]=33;reject=true;}
                if(trial%17==3){r[5]=RAM-1;reject=true;}
            } else if(ip==op.parent || ip==op.append || ip==op.factors || ip==op.coord) {
                p[12]=p[33]=0x180;p[13]=p[34]=0;
                mem[0x182]=(rng()&0x7fff)|0x800;
                mem[0x206]=0x260;mem[0x207]=0;
                mem[0x208]=trial%3?0x300:0;mem[0x209]=0;
                mem[0x26f]=rng()%20;mem[0x272]=0x400;mem[0x273]=0;
                mem[0x375]=rng();
                if(trial%2)mem[0x182]&=~64;
                if(trial%17==0){p[12]=p[33]=bp-1;reject=true;}
                if(trial%17==1){p[13]=p[34]=1;reject=true;}
                if(trial%17==2){r[5]=RAM-10;reject=true;}
                if(ip==op.parent && d->model==DV_25){p[29]=p[33];p[30]=p[34];}
                if(trial%17==3 && ip==op.append){mem[0x182]=0;mem[0x272]=bp-1;reject=true;}
            } else if(ip==op.indices[0] || ip==op.indices[1]) {
                U slot=ip==op.indices[1]?7:d->model==DV_25?16:15;
                d->put_pair(p+slot,trial%2?0x153000+rng()%4096:0xc000+rng()%5000);
                if(trial%19==0){p[slot+1]=0x60;reject=true;}
                if(trial%19==1){r[5]=RAM-1;reject=true;}
            } else if(ip==op.effect_cell) {
                p[42]=0x180;p[43]=0;p[6]=trial%4;
                p[22]=1+rng()%100;
                U base=trial%2?0x200:0x159810;
                d->put_pair(mem+0x186,base);
                if(trial%17==0){p[42]=H(bp+1);reject=true;}
                if(trial%17==1){p[43]=1;reject=true;}
                if(trial%17==2){r[0]--;reject=true;}
                if(trial%17==3){p[6]=1;p[22]=0;reject=true;}
            }
            b=a;memcpy(ref->ram,d->ram,2*RAM);
            memcpy(ref->state->regs,d->state->regs,sizeof d->state->regs);
            d->pc=ref->pc=ip;
            U n=0;
            if(fifo) {
                U to=ip,sr=r[6];int cost=0;
                n=d->ark_fifo(r,mem,sr,to,d->pc,cost,budget);
                if(n){r[6]=(sr&0xffc0)|(to>>16);r[7]=H(to);a.m_icount=100-cost;}
            } else n=d->native_bp(ip,r[6],d->word(ip),budget);
            if(n>budget || (reject && n))fprintf(stderr,"ip %05x n %u budget %u reject %d trial %u\n",ip,n,budget,reject,trial);
            assert(n<=budget && (!reject || !n));
            for(U j=0;j<n;j++) {
                ref->pc=ref->cpu.pc();
                H word=ref->word(ref->pc);
                ref->cpu.add_lpc(1);b.m_icount=100;ref->cpu.execute_one(word);
            }
            assert(!d->io_error && !ref->io_error);
            if(ref->pc!=d->pc || memcmp(&a,&b,sizeof a) || memcmp(d->ram,ref->ram,2*RAM)) {
                fprintf(stderr,"case %x trial %u at %u/%u pc %x/%x sb %x/%x costs %d/%d\n",ip,trial,n,budget,d->pc,ref->pc,a.m_sb,b.m_sb,a.m_icount,b.m_icount);
                for(int j=0;j<16;j++)if(r[j]!=b.m_r[j])fprintf(stderr,"r%d=%x/%x ",j,r[j],b.m_r[j]);
                for(int j=0;j<int(RAM);j++)if(d->ram[j]!=ref->ram[j])fprintf(stderr,"m%x=%x/%x ",j,d->ram[j],ref->ram[j]);
                fprintf(stderr,"\n");
                return 1;
            }
            assert(!memcmp(d->state->regs,ref->state->regs,sizeof d->state->regs));
            if(n)++checked;else ++refused;
        }
        assert(checked && refused);
        printf("%05x: %u matched, %u unchanged fallbacks\n",ip,checked,refused);
    }
    // Artificial opcode sequences exercise overlapping memory and every
    // budget cutoff, even if the next opcode is another fast-path site.
    constexpr U at=0x30000;
    H *q=reinterpret_cast<H *>(d->boot)+(at-BOOT);
    H *qref=reinterpret_cast<H *>(ref->boot)+(at-BOOT);
    for(U k=0;k<2;k++)for(U trial=0;trial<12000;trial++) {
        U *r=a.m_r;
        for(int j=1;j<=4;j++)r[j]=H(rng());
        r[5]=0x2100;r[6]=(rng()&0xffc0)|(at>>16);r[7]=H(at);
        r[0]=r[5]-5+rng()%64;
        a.m_sb=rng()&15;
        for(unsigned i=0;i<64;++i)d->ram[r[5]+i]=H(rng());
        U size;
        if(k) {
            q[0]=0x9800|(rng()&63);q[1]=0xd888;q[2]=0x9841;
            size=3;
        } else {
            q[0]=0x9400|(rng()%63);q[1]=q[0]+513;q[2]=0x0908;
            q[3]=rng()%10;q[4]=0xd4d4;q[5]=0xd6c4;
            size=5;
        }
        memcpy(qref,q,6*sizeof(H));
        b=a;memcpy(ref->ram,d->ram,2*RAM);
        d->pc=ref->pc=at;
        U n=trial%2?size:1+rng()%size;
        assert(!d->local_run(n));
        for(U j=0;j<n;j++) {
            ref->pc=ref->cpu.pc();
            H word=ref->word(ref->pc);
            ref->cpu.add_lpc(1);b.m_icount=100;ref->cpu.execute_one(word);
        }
        assert(ref->pc==d->pc && !memcmp(&a,&b,sizeof a));
        assert(!memcmp(d->ram,ref->ram,2*RAM));
    }
    puts("24000 instruction sequences matched");
    // Synthetic test textures. The back plane must be restored in full
    // if only the very last pixel of the top plane is transparent.
    assert(d->tiles);
    Digivice::Object objects[128]={};
    Digivice::Damage clip;
    memset(clip.left,0,sizeof clip.left);memset(clip.right,128,sizeof clip.right);
    B slots[4][128]={},count[4]={4,0,4,0};
    for(int i=0;i<8;++i) {
        auto &p=objects[i];
        slots[i<4?0:2][i%4]=B(i);
        p.x=(i&1)*64;p.y=((i>>1)&1)*64;p.w=p.h=p.dw=p.dh=64;
        p.attr=0xf1;p.address=0x22000+2048*i;p.zoom=32;p.opacity=64;
        memset(d->boot+p.address,i<4?0x11:0x22,2048);
    }
    d->canvas->rgb[1]=0x001f;d->canvas->rgb[2]=0xf800;d->canvas->rgb[3]=DV_CLEAR;
    for(int mode=0;mode<6;mode++) {
        d->boot[objects[7].address+2047]=mode==1?0x23:0x22;
        objects[7].opacity=mode==2?63:64;
        objects[7].x=mode==3?65:64;
        objects[7].angle=mode==4?1:0;
        objects[7].zoom=mode==5?31:32;
        memset(d->tiles->keys,0,sizeof d->tiles->keys);
        d->pair_banks=0;
        unsigned layer=0;
        assert(d->covering_plane(objects,slots,count,clip,layer)==4);
        assert(layer==(mode==0?2u:0u));
        for(unsigned j=0;j<128*128;++j)
            assert(d->pixels[j]==(mode?0x001f:0xf800));
        if(mode==1) {
            for(int j=4;j<8;++j)d->paint_native(objects[j],clip);
            for(unsigned j=0;j<128*128;++j)
                assert(d->pixels[j]==(j==128*128-1?0x001f:0xf800));
        }
    }
    puts("Opaque, transparent, blended, shifted, rotated and scaled layers matched");
    dv_close(d);dv_close(ref);
}
