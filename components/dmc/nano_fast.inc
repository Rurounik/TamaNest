// SPDX-License-Identifier: GPL-3.0-or-later
// Blue Lock only. The first 0x30000 bytes are pinned and the entire
// immutable body has to match before any of these sites are reachable.
inline bool Nano::fast(U pc,U *r) {
    // Charges are in unSP cycles. Whole helpers include the entry opcode.
    // Loops left on their final iteration bill only the skipped iterations.
    auto &budget=cpu.m_core->m_icount;
    switch(pc) {
    case 0x207ca1: {
        // Divider one, no gate transition. Leave the vector, stack,
        // RETI and every start/end of a tone to the original program.
        auto p=s.ram;
        if(!cpu.m_core->m_irq || !p[0x283] || p[0x2b5] || p[0x2b6]!=1 ||
           !p[0x2b7] || p[0x2b7]>0x7fff || budget<133)return false;
        r[3]=0x2b7;r[4]=--p[0x2b7];
        r[6]=0x20;r[7]=0x7cd3;budget-=133;
        return true;
    }
    case 0x210c5f: {
        // Follow the 22-word layer descriptor after the draw callback.
        // Only short RAM chains without a far pointer qualify.
        U bp=r[5];
        if(bp<0x380 || bp>RAM-69 || s.ram[bp+2] || budget<47)return false;
        U obj=s.ram[bp+1];
        if(obj<0x33b || obj+22>bp || s.ram[obj+21])return false;
        s.ram[bp+1]=r[2]=s.ram[obj+20];
        r[3]=obj+21;r[4]=0;r[6]=0x121;r[7]=0xa57;
        budget-=47;
        return true;
    }
    case 0x210a57: {
        // Layer intersection. Even a small moving ball can walk the
        // background, target and hidden effect on every scanline.
        U bp=r[5];
        if(bp<0x380 || bp>RAM-69 || r[0]+1!=bp)return false;
        H *p=s.ram+bp;
        U obj=p[1];
        if(p[2] || obj<0x33b || obj+22>bp-27)return false;
        const H *a=s.ram+obj;
        if(a[19]==1 || a[19]==0x11) {
            p[30]=obj;r[3]=obj+19;r[4]=0;r[6]=0x161;r[7]=0xc5f;
            cpu.m_core->m_sb=8|(cpu.m_core->m_sb>>1);
            budget-=72;
            return true;
        }
        if(a[19]!=3 || a[8] || a[10] || p[62] || p[64] || p[66] || p[68])
            return false;
        int x=int16_t(a[3]),y=int16_t(a[5]),w=a[7],h=a[9],line=p[0];
        int left=p[65],top=p[67],right=left+p[61],bottom=top+p[63];
        if(a[4]!=(x<0?0xffff:0) || a[6]!=(y<0?0xffff:0) ||
           x < -256 || y < -256 || x>256 || y>256 || !w || w>256 || !h || h>256 ||
           x+w<0 || y+h<0 || right>128 || bottom>128 || !p[61] || !p[63] ||
           x==right || x+w==left || line<top || line>=bottom)return false;
        // The ROM tests the four edges in order, then the scanline.
        // Preserve even popped arguments, compare flags and branch costs.
        p[30]=obj;
        p[-11]=bp;p[-10]=0x21;p[-9]=0xa8e;p[-8]=obj+3;
        p[-7]=0;p[-6]=obj+7;p[-5]=0;p[-4]=bp+65;p[-3]=0;p[-2]=bp+61;p[-1]=0;
        auto skip=[&](U cost,U lhs,U rhs) {
            r[1]=r[2]=0;r[3]=lhs;r[4]=rhs;r[6]=0x161;r[7]=0xc5f;
            cpu.m_core->m_sb=8|(cpu.m_core->m_sb>>1);
            budget-=cost;
            return true;
        };
        p[-27]=left;p[-26]=0;p[-25]=x+w;p[-24]=0;
        if(left>x+w)return skip(386,left,x+w);
        p[-23]=a[3];p[-22]=a[4];p[-21]=right;p[-20]=0;
        if(x>right)return skip(543,x,right);
        p[-19]=top;p[-18]=0;p[-17]=y+h;p[-16]=0;
        if(top>y+h)return skip(718-(x<0?34:0),top,y+h);
        p[-15]=a[5];p[-14]=a[6];p[-13]=bottom;p[-12]=0;
        if(y>bottom)return skip(887-(x<0?34:0),y,bottom);
        p[31]=0;p[32]=line;p[33]=a[5];p[34]=a[6];
        if(line<y) {
            r[1]=1;r[2]=0;r[3]=line;r[4]=y;r[6]=0x2a1;r[7]=0xc5f;
            cpu.m_core->m_sb=0;
            budget-=1004-(x<0?34:0);
            return true;
        }
        p[35]=0;p[36]=line;p[37]=y+h;p[38]=0;
        if(line>=y+h) {
            r[1]=h;r[2]=0;r[3]=line;r[4]=y+h;r[7]=0xc5f;
            r[6]=line==y+h?0x161:0x61;
            cpu.m_core->m_sb=0;
            budget-=1161-(x<0?34:0)-(y<0?49:0);
            return true;
        }
        const bool cropLeft=x<left,cropRight=!cropLeft && x+w>right;
        int dy=line-y;
        U src=dy*w+(cropLeft?left-x:0);
        p[39]=a[3];p[40]=a[4];
        p[41]=left;p[42]=0;
        if(cropLeft) {
            p[43]=p[61];p[44]=p[45]=0;p[46]=x+w-left;
        } else {
            p[47]=x+w;p[48]=0;p[49]=right;p[50]=0;
        }
        p[56]=cropRight?0:w;p[57]=cropRight?w:0;
        p[3]=std::min(right,x+w)-std::max(x,left);
        p[4]=H(src);p[5]=src>>16;
        // Build the seven on-stack arguments for the cartridge's actual
        // draw callback. It resolves the current renderer via RAM[0x339].
        p[51]=a[3];p[52]=a[4];p[53]=left;p[54]=0;p[55]=std::max(0,x-left);
        p[-7]=obj;p[-6]=0;p[-5]=p[4];p[-4]=p[5];p[-3]=p[3];p[-2]=p[55];p[-1]=0;
        r[0]=bp-8;r[1]=r[2]=p[4];r[3]=bp-1;r[4]=0;
        r[6]=0x21;cpu.m_core->m_sb=1;
        // Signed X and each clipping branch have different compare paths.
        budget-=cropLeft ? 1976+(x>=0?85:0)+(x+w>right?10:0)
                         : 1982+(x>left?37:0)+(cropRight?95:0);
        if(y<0)budget+=49;
        r[7]=0xc53;
        return true;
    }
    case 0x20ec9e:case 0x20ee79:case 0x20f124: {
        // The three 4-word SPI descriptor copies all use the same loop.
        // The third receives its destination by pointer from the caller.
        U bp=r[5];
        if(bp<0x338 || bp>RAM-64)return false;
        H *p=s.ram+bp;
        bool outer=pc==0x20f124;
        U src=outer?1:pc==0x20ec9e?9:20;
        U dst=outer?p[17]:bp+13;
        if(outer && (p[18] || dst<bp+21 || dst>RAM-4))return false;
        H *args=p+(outer?5:pc==0x20ec9e?29:39);
        for(unsigned i=0;i<4;i++)s.ram[dst+i]=p[src+i];
        args[0]=bp+src;args[1]=0;args[2]=dst;args[3]=0;
        args[4]=4;args[5]=args[6]=args[7]=0;
        p[outer?13:50]=p[src+3];
        r[1]=4;r[2]=r[3]=r[4]=0;
        r[6]=0x160;
        budget-=outer?664:658;
        r[7]=outer?0xf156:pc==0x20ec9e?0xecd1:0xeeac;
        return true;
    }
    case 0x20eed8: {
        // Doubled indexed sprites use two software divisions of the
        // same offset. Fuse only the aligned, single-word row case.
        // Cost depends on the normalized dividend and set quotient bits.
        U bp=r[5];
        if(bp<0x380 || bp>RAM-64 || r[0]+1!=bp || budget<3000)return false;
        H *p=s.ram+bp;
        U src=p[56],w=p[14],stride=2*w;
        if((w!=40 && w!=64) || p[57] || src<2*stride || src>=16384 ||
           (src&1) || cpu.m_core->m_sb || r[6]!=0x120)return false;
        U q=src/stride,rem=src-q*stride;
        U bits=1+__builtin_clz(stride)-__builtin_clz(src);
        U base=stride<<(bits-1);
        if(bits>8 || (rem<<bits)>0xffff)return false;
        U cost=1764+176*(bits-2)+36*(__builtin_popcount(q)-1);
        p[-26]=0x2e0;p[-25]=0x1916;p[-24]=rem<<bits;p[-23]=0;p[-22]=bits;
        p[-19]=q;p[-18]=0;p[-17]=bp-9;p[-16]=0x120;p[-15]=0x1873;
        p[-14]=src;p[-13]=0;p[-12]=base;p[-11]=0;p[-10]=0xffff;
        p[-9]=__builtin_clz(stride);p[-8]=__builtin_clz(src);
        p[-7]=bp;p[-6]=0x120;p[-5]=0xef11;p[-4]=w;p[-3]=0;p[-2]=q>>1;p[-1]=0;
        p[24]=rem>>1;p[25]=0;p[26]=q;p[27]=0;p[47]=0;
        r[0]=bp-6;r[1]=p[56]=(q>>1)*w+(rem>>1);
        r[2]=r[3]=r[4]=0;r[7]=0xef16;
        cpu.m_core->m_sb=(q&1)<<2;
        budget-=cost;
        return true;
    }
    case 0x2018f8:case 0x201ce7: {
        // Paired unsigned quotient/remainder loops for pixel addressing.
        // Restrict to small operands that never reach the high word.
        if(r[5]<0x338 || r[5]>RAM-12 || r[1]>=32768 || r[2] || cpu.m_core->m_sb)return false;
        H *p=s.ram+r[5];
        unsigned divisor=p[9],bits=p[11]+1;
        if(p[2] || p[3] || p[10] || !divisor || divisor>=32768 || r[1]>=2*divisor || bits>15)return false;
        budget-=bits*88-2;
        U v=r[1],q=0;
        while(bits--) {
            q<<=1;
            r[3]=v>=divisor?q+1:divisor;
            if(v>=divisor){budget-=18;++q;v-=divisor;}
            v<<=1;
        }
        p[2]=q;p[11]=0xffff;
        r[1]=v;r[4]=0xffff;r[6]=(r[6]&0xfc00)|0x2e0;
        r[7]=pc==0x2018f8?0x1913:0x1d02;
        return true;
    }

    case 0x10: {
        // SPI read helper copied by the cartridge to RAM. It disables
        // interrupts for the entire transfer. Keep the guest return and
        // its saved segment and status. Fall through for other RAM code.
        if(r[0]>RAM-8 || s.ram[0x10]!=0x0908 || s.ram[0x92]!=0x9a90)return false;
        auto args=s.ram+r[0]+3;
        U dst=args[0],n=args[2],src=args[3]|(U(args[4])<<16);
        if(args[1] || !n || n>256 || dst>RAM-n || src<0x200000 || src>=0x600000)
            return false;
        U offset=(src-0x200000)*2;
        if(offset+2*n>NANO_BYTES)return false;
        budget-=363+53*n;
        r[1]=dst;r[2]=n;r[3]=args[3];r[4]=args[4];
        while(n) {
            // An SD-backed page is valid only until the next cache miss.
            U chunk=std::min(n,(4096-(offset&4095))/2);
            auto p=rom.ptr(offset);
            if(p)memcpy(s.ram+dst,p,chunk*2);
            else memset(s.ram+dst,0,chunk*2);
            dst+=chunk;n-=chunk;offset+=2*chunk;
        }
        cpu.m_core->m_sb=0;
        cpu.m_core->m_enable_fiq=cpu.m_core->m_enable_irq=1;
        r[7]=0x92;
        return true;
    }
    case 0x2056f3:case 0x2056c6: {
        // Send whole RGB565 spans, leaving the last pixel, final flags
        // and chip-select transition to the original code.
        auto &lcd=s.display;
        bool copy=pc==0x2056f3;
        U n=r[copy?2:4];
        if(n<2 || n>SIDE*SIDE || lcd.cmd!=0x2c || lcd.partial || !(s.io[1]&16))
            return false;
        if(copy && (n>RAM || r[1]>RAM-n))return false;
        // Contiguous scanline in an unclipped RAMWR window. The final
        // pixel (including row advance) still goes through the panel.
        if(copy && lcd.x>=2 && lcd.x+n<=SIDE+2 && lcd.x+n-1<=lcd.right &&
           U(lcd.y-1)<SIDE) {
            memcpy(lcd.pixels+(lcd.y-1)*SIDE+(lcd.x-2),s.ram+r[1],(n-1)*2);
            lcd.x+=n-1;r[1]+=n-1;
        } else {
            if(n>128)n=128;
            for(U i=1;i<n;++i)lcd.pixel(copy?s.ram[r[1]++]:H(r[1]));
        }
        budget-=(n-1)*(copy?63:57);
        r[copy?2:4]-=n-1;
        if(!s.dirty){mark_window();s.dirty=1;}
        return false;
    }
    case 0x20ee3e: {
        // Constant-colour spans in the line compositor. Keep the last
        // iteration so the guest publishes its normal scratch and flags.
        if(r[5]<0x338 || r[5]>RAM-64)return false;
        H *p=s.ram+r[5];
        U n=p[0x3a],dst=p[1];
        if(n<2 || p[2] || dst<0x2b8 || dst+n>0x338)return false;
        budget-=82*(n-1);
        std::fill_n(s.ram+dst,n-1,p[0x13]);
        p[1]+=n-1;
        p[0x3a]=1;
        return false;
    }
    case 0x20ede2:case 0x20ed66:case 0x20f04b:case 0x20ef98: {
        // Packed pairs of 8-bit indices, forward/reversed, original
        // width or doubled. The guest handles odd endpoints, reversed
        // tails and any final pair that straddles an IRQ boundary.
        if(r[5]>RAM-64)return false;
        H *p=s.ram+r[5];
        const bool twice=pc>=0x20ef98;
        int dir=(pc==0x20ed66 || pc==0x20ef98)?-1:1;
        unsigned stride=twice?4:2;
        U remain=p[0x3a];
        if(remain<=stride || remain>SIDE || p[2] || p[6] || p[8] ||
            p[7]<0x198 || p[7]>=0x218 || p[5]!=0x98 || (twice && p[0]))return false;
        int out=p[1];U src=p[7],pairs=(remain-1)/stride;
        int last=out+dir*int(pairs*stride-1);
        if(src+pairs>0x218 || out<0x2b8 || out>=0x338 || last<0x2b8 || last>=0x338)
            return false;
        budget-=pairs*(twice?609:275);
        for(U j=0;j<pairs;++j) {
            H packed=s.ram[src++];
            for(int b=0;b<=8;b+=8) {
                H c=s.ram[0x98+((packed>>b)&255)];
                if(c!=0x7e0) {
                    budget-=twice?48:24;
                    r[2]=c;
                    s.ram[out]=c;
                    if(twice)s.ram[out+dir]=c;
                }
                out+=dir*(twice?2:1);
            }
        }
        p[1]=H(out);p[7]=H(src);p[0x3a]=H(remain-pairs*stride);
        if(dir<0 || p[0x3a]!=stride || src>=0x218 || out+stride>0x338 ||
           budget<(twice?692:343) || r[5]<0x380 || (r[6]&0xfc00))return false;
        // The forward loop finishes its second index, advances the
        // source, then returns through the normal epilogue at 20f0b7.
        H packed=s.ram[src];
        budget-=twice?596:295;
        for(unsigned b=0;b<16;b+=8) {
            H c=s.ram[0x98+((packed>>b)&255)];
            p[19]=c;
            if(c!=0x7e0) {
                budget-=twice?48:24;
                r[2]=c;s.ram[out]=c;
                if(twice)s.ram[out+1]=c;
            }
            out+=twice?2:1;
        }
        if(twice)p[28]=1;
        p[1]=out;p[7]=r[3]=src+1;p[58]=0;
        r[4]=0;r[6]=0x160;r[7]=0xf0b7;
        cpu.m_core->m_sb=(packed>>4)&15;
        return true;
    }
    default:return false;
    }
}
