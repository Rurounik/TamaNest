// SPDX-License-Identifier: GPL-3.0-or-later
// 16-kbit/s G.722.1 transform for the two cartridge streaming channels.
// Codebooks are read from the verified, pinned cartridge. No audio assets.
// The scratch space is shared by both decoders on the emulation task.
struct StreamTransform {
    struct Complex {
        float re,im;
        Complex mul(Complex b) const {return {re*b.re-im*b.im,im*b.re+re*b.im};}
    };
    Complex rot[160],twiddle[160],work[160];
    float window[320],coeff[320],dct[320];
    StreamTransform() {
        constexpr float unit=3.14159265359f/320;
        for(int i=0;i<160;i++) {
            float a=unit*(i+.125f),b=4*unit*i;
            rot[i]={cosf(a),sinf(a)};
            twiddle[i]={cosf(b),sinf(b)};
        }
        for(int i=0;i<320;i++)window[i]=sinf(unit*.5f*(i+.5f));
    }
    // Fixed strides for the 32-point stages. Put the bit-reversed
    // permutation into the five input streams, then reuse each phase
    // for all butterflies in the group. No changes to PCM rounding.
    template<unsigned span>
    void stage() {
        for(unsigned j=0;j<span;j++) {
            const Complex phase=twiddle[j*(80/span)];
            for(unsigned k=j;k<160;k+=2*span) {
                Complex a=work[k],b=work[k+span].mul(phase);
                work[k]={a.re+b.re,a.im+b.im};
                work[k+span]={a.re-b.re,a.im-b.im};
            }
        }
    }
    // DCT-IV via five interleaved 32-point inverse FFTs and a radix-5 merge.
    void transform() {
        for(unsigned j=0;j<32;j++) {
            unsigned k=((j&1)<<4)|((j&2)<<2)|(j&4)|((j&8)>>2)|(j>>4);
            for(unsigned t=0;t<5;t++) {
                unsigned i=5*j+t;
                work[k+32*t]=rot[i].mul({coeff[2*i],-coeff[319-2*i]});
            }
        }
        stage<1>();stage<2>();stage<4>();stage<8>();stage<16>();
        for(int r=0;r<160;r++) {
            Complex a=work[r%32];
            // Walk the same phase sequence without a remainder per tap.
            // Preserve floating point accumulation order and PCM rounding.
            int phase=r;
            for(int t=1;t<5;t++) {
                Complex b=work[32*t+r%32].mul(twiddle[phase]);
                phase+=r;
                if(phase>=160)phase-=160;
                a.re+=b.re;a.im+=b.im;
            }
            a=a.mul(rot[r]);
            dct[2*r]=a.re;dct[319-2*r]=a.im;
        }
    }
    struct Bits {
        const H *src,*rom;
        int pos=0;
        int bit() {
            if(pos>=320) {pos=321;return 0;}
            int n=pos++;
            return (src[n>>4]>>(15-(n&15)))&1;
        }
        int get(int n) {int v=0;while(n--)v=2*v+bit();return v;}
        int symbol(int root) {
            int node=0;
            for(int i=0;i<24;i++) {
                int p=root+2*node+bit();
                if(p<0xadc3 || p>=0xba8b) break;
                node=int16_t(rom[p-BOOT]);
                if(node<=0)return -node;
            }
            pos=321;return 0;
        }
    };
    bool decode(const H *rom,const H *src,H *out,H *overlap,H *seed) {
        Bits bits{src,rom};
        int power[14],hi[14],lo[14],moves[31];
        power[0]=bits.get(5)-7;
        for(int i=1;i<14;i++)
            power[i]=std::clamp(power[i-1]+bits.symbol(0xad95+46*i)-12,-24,39);
        const int rate=bits.get(4),avail=320-bits.pos;
        if(avail<0)return false;
        const H *cost=rom+(0xb099-BOOT);
        int threshold=-32;
        for(int s=32;s;s>>=1) {
            int sum=0;
            for(int p:power)sum+=cost[std::clamp((threshold+s-p)>>1,0,7)];
            if(sum>=avail-32)threshold+=s;
        }
        int high=0;
        for(int i=0;i<14;i++) {
            hi[i]=lo[i]=std::clamp((threshold-power[i])>>1,0,7);
            high+=cost[hi[i]];
        }
        int low=high,first=15,end=15;
        for(int n=0;n<15;n++) {
            int band=-1;
            if(high+low>avail*2) {
                int best=-999;
                for(int i=0;i<14;i++) {
                    int score=threshold-power[i]-2*lo[i];
                    if(lo[i]<7 && score>=best) {best=score;band=i;}
                }
                if(band<0)break;
                int c=lo[band]++;
                low+=cost[c+1]-cost[c];moves[end++]=band;
            } else {
                int best=999;
                for(int i=0;i<14;i++) {
                    int score=threshold-power[i]-2*hi[i];
                    if(hi[i] && score<best) {best=score;band=i;}
                }
                if(band<0)break;
                int c=hi[band]--;
                high+=cost[c-1]-cost[c];moves[--first]=band;
            }
        }
        if(first+rate>end)return false;
        for(int i=0;i<rate;i++)++hi[moves[first+i]];
        std::fill_n(coeff,320,0.f);
        for(int i=0;i<14;i++) {
            int c=hi[i];
            // All legal powers are in [-24,39]. Scaling a normal
            // binary32 by a power of two changes only its exponent.
            static_assert(sizeof(float)==sizeof(U));
            float scale=(power[i]&1)?1.41421356f:1.f;
            U bits32;
            memcpy(&bits32,&scale,sizeof bits32);
            bits32+=U(power[i]>>1)<<23;
            memcpy(&scale,&bits32,sizeof scale);
            float *dst=coeff+20*i;
            if(c<7) {
                constexpr int radix[]={14,10,7,5,4,3,2};
                const int dim=c<3?2:c<5?4:5,root=rom[0xba8b-BOOT+c];
                const H *q=rom+(0xb019-BOOT)+16*c;
                for(int k=0;k<20;k+=dim) {
                    int v=bits.symbol(root);
                    for(int j=dim-1;j>=0;j--) {
                        dst[k+j]=q[v%radix[c]]*(scale/4096.f);v/=radix[c];
                    }
                    for(int j=0;j<dim;j++)if(dst[k+j] && !bits.bit())dst[k+j]=-dst[k+j];
                    if(bits.pos>320) {
                        std::fill_n(dst,20,0.f);
                        for(int j=i;j<14;j++)hi[j]=7;
                        c=7;break;
                    }
                }
            }
            if(c>=5) {
                float noise=scale*(c==5?.1767767f:c==6?.25f:.7071068f);
                for(int k=0;k<20;k+=10) {
                    H rnd=seed[0]+seed[3];
                    if(rnd&0x8000)++rnd;
                    seed[3]=seed[2];seed[2]=seed[1];seed[1]=seed[0];seed[0]=rnd;
                    for(int j=0;j<10;j++,rnd>>=1)if(!dst[k+j])dst[k+j]=(rnd&1)?noise:-noise;
                }
            }
        }
        transform();
        constexpr float gain=1.789f;
        auto pcm=[](float v){return H(int(std::clamp(v,-32768.f,32767.f)));};
        for(int i=0;i<160;i++) {
            float a=dct[159-i]*gain,b=int16_t(overlap[i]);
            out[i]=pcm(window[i]*a+window[319-i]*b);
            out[319-i]=pcm(window[319-i]*a-window[i]*b);
            overlap[i]=pcm(dct[160+i]*gain);
        }
        return true;
    }
};
