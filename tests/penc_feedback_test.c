// SPDX-License-Identifier: GPL-3.0-or-later
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "penc_motion.h"
#include "penc_feedback.h"

static bool sample(PencMotion *m,int ms,double x,double y,double z){
    int16_t a[3]={(int16_t)lrint(8192*x),(int16_t)lrint(8192*y),(int16_t)lrint(8192*z)};
    return penc_motion_sample(m,a,(int64_t)ms*1000);
}

static void strokes(void){
    const double tau=6.283185307179586;
    const double hz[]={1.5,2,2.5,3,4,5,6,6.66,7};
    for(unsigned k=0;k<sizeof hz/sizeof hz[0];++k){
        for(int axis=0;axis<3;++axis)for(int jitter=0;jitter<2;++jitter){
            PencMotion m={0};
            int n=0,last=0;
            for(int t=0;t<7500;t+=8+(jitter?t%5:0)){
                double cycle=(t-240)*hz[k]/1000.0;
                double v=cycle>=0 && cycle<10 ? 1.5*sin(tau*cycle) : 0;
                if(sample(&m,t,axis==0?v:0,axis==1?v:0,axis==2?1+v:1)){
                    assert(cycle>=n && cycle<n+.45 && t-last>=136);
                    ++n;
                    last=t;
                }
            }
            assert(n==10);
        }
    }
    // One jolt, a late return and a weaker recoil. Then accelerate
    // in a new direction after a pause. Ignore the isolated spike.
    PencMotion m={0};
    int n=0;
    for(int t=0;t<1600;t+=8){
        double x=t==96 ? -3.9 :
                 (t>=200 && t<232) ? 2.9 :
                 (t>=360 && t<392) ? -2.4 :
                 (t>=440 && t<464) ? .79 : 0;
        double y=(t>=848 && t<872)?-1.2 : (t>=952 && t<976)?1 : 0;
        if(sample(&m,t,x,y,1)){
            assert(t==(n?856:208));
            ++n;
        }
    }
    assert(n==2);
    penc_settle(&m,0);
    for(int t=0;t<2200;t+=8){
        double tilt=t*tau/8200;
        assert(!sample(&m,t,sin(tilt),.015*cos(t),cos(tilt)));
    }
    // Saturation, missed polls and a new key must never shorten the guard.
    penc_settle(&m,120000);
    for(int t=0;t<320;t+=8){
        double x=t<80?3.99:(t>=136 && t<=152)?-3.99:0;
        if(t>=160 && t<224)continue;
        assert(sample(&m,t,x,0,1)==(t==144));
    }
}

static void mixer(void){
    assert(PENC_RATE==32000 && PENC_FRAMES==PENC_RATE*320/1000 && PENC_FADE==96);
    PencFeedback fx={0};
    int16_t block[256]={0};
    assert(!penc_mix(&fx,block,256,100));
    for(int level=1;level<=2;++level){
        fx.request=level;
        for(unsigned pos=0;pos<PENC_FRAMES;pos+=256){
            memset(block,0,sizeof block);
            assert(penc_mix(&fx,block,256,100));
            for(unsigned i=0;i<256;i++){
                int expected=pos+i<PENC_FRAMES ? penc_karakara[pos+i]*level*112/200 : 0;
                assert(block[i]==expected);
            }
        }
        assert(!fx.level && !fx.old_level && !penc_mix(&fx,block,256,100));
    }
    // Retrigger at the 136 ms guard, while the original swing is still playing.
    for(int hit=0;hit<12;++hit){
        fx.request=2;
        for(unsigned j=0;j<17;++j){
            memset(block,0,sizeof block);
            assert(penc_mix(&fx,block,256,75));
            for(unsigned i=0;i<256;++i){
                unsigned pos=j*256+i;
                int sound=penc_karakara[pos]*2;
                if(hit && pos<PENC_FADE){
                    int t=(int)pos;
                    sound=(2*penc_karakara[17*256+t]*(PENC_FADE-t)+sound*t)/PENC_FADE;
                }
                assert(block[i]==sound*106/200);
            }
        }
        assert(fx.pos==4352 && !fx.old_level);
    }
    assert(!penc_mix(&fx,block,256,0));
    assert(!penc_mix(&fx,block,256,100));
    fx.request=2;
    for(unsigned pos=0;pos<PENC_FRAMES;pos+=256){
        for(unsigned i=0;i<256;i++)block[i]=(i&1)?-32768:32767;
        assert(penc_mix(&fx,block,256,100));
        for(unsigned i=0;i<256;i++)assert(block[i]==((i&1)?-32768:32767));
    }
    fx.request=1;
    penc_stop(&fx);
    assert(!penc_mix(&fx,block,256,100));
}

// Check every signed sample against the PIX9 data times one fixed gain.
// Keep the original buzzer contribution, headroom and mute behaviour.
static void volume_steps(void){
    static const int gains[]={0,10,20,30,40,50,60,70,80,90,100,101,102,103,105,106,107,108,110,111,112};
    static const int16_t tone[]={0,-2300,5000,-10000,16000,-32000,32767,-32768};
    for(unsigned j=0;j<sizeof gains/sizeof gains[0];j++){
        for(int level=1;level<=2;level++)for(int beep=0;beep<=1;beep++){
            PencFeedback fx={.request=(unsigned)level};
            int16_t pcm[256];
            for(unsigned pos=0;pos<PENC_FRAMES;pos+=256){
                for(unsigned i=0;i<256;i++)pcm[i]=beep?tone[i%8]:0;
                assert(penc_mix(&fx,pcm,256,(int)j*5)==(j!=0));
                for(unsigned i=0;i<256;i++){
                    int base=beep?tone[i%8]:0;
                    int room=32768-(base<0?-base:base);
                    int gain=(beep && gains[j]>100) ? 100 : gains[j];
                    int v=penc_karakara[pos+i]*level*gain/200;
                    assert(v>=-32768 && v<=32767);
                    assert(pcm[i]==base+(int64_t)v*room/32768);
                }
            }
            assert(!fx.level && !fx.old_level);
        }
    }
}

// Reproduce the approved five-second preview at the default SOUND 50%.
// One isolated swing, four normal swings and eight rapid swings.
static void preview(void){
    static const unsigned times[]={
        200, 1064,1472,1848,2232, 3120,3296,3472,3648,3824,4000,4168,4344
    };
    const unsigned count=sizeof times/sizeof times[0];
    PencFeedback fx={0};
    unsigned next=0;
    for(unsigned ms=0;ms<5000;ms+=8){
        int16_t block[256]={0};
        if(next<count && ms==times[next]){
            fx.request=2;
            ++next;
        }
        penc_mix(&fx,block,256,50);
        for(unsigned i=0;i<256;i++){
            uint16_t word=(uint16_t)block[i];
            putchar(word & 255);
            putchar(word >> 8);
        }
    }
    assert(next==count && !fx.level && !fx.old_level && !ferror(stdout));
}

int main(int argc,char **argv){
    if(argc==2 && !strcmp(argv[1],"--preview")){
        preview();
        return 0;
    }
    strokes();
    mixer();
    volume_steps();
    puts("PASS PenC motion, return, mute, retrigger and mixer");
    return 0;
}
