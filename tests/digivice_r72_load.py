# SPDX-License-Identifier: GPL-3.0-or-later
"""Synthetic CPU pressure comparison for the live worker. Linux, Python 3 and G++.
python3 tests/digivice_r72_load.py /path/to/checkout /path/to/own-d-ark.bin 1700
Append --selector for the R73 menu sequence in Native mode.
The checkout may be R71, R72 or R73. Instrument only a disposable local copy.
"""
from pathlib import Path
import subprocess
import sys
import tempfile

DRIVER = r"""
#include <cassert>
#include <cmath>
#include <initializer_list>
#include <utility>
#include <unistd.h>
static unsigned dispatches;
#include "digivice.cpp"
static DvTween buffers[2];
static const char *rom;
static unsigned ns, intervals, late, turns;
static bool selector_test;
static uint64_t duration;
static void run(const char *name,const char *state,unsigned end,
                std::initializer_list<std::pair<unsigned,unsigned>> input,
                unsigned walk=0,const char *save=nullptr) {
    const char *why=nullptr;
    auto d=dv_open(rom,ARK,&why);
    assert(d && dv_has_mask(d));
    dv_square(d,true);
    if(state)assert(dv_load(d,state));
    const uint64_t start=duration;
    uint64_t wall=0,sim=0,yield=18000,previous=0;
    unsigned frames=0,fraction=0,calls=0,over=0;
    bool sent=false;
    for(unsigned n=0;n<end*2500 && frames<end;n++) {
        unsigned due=wall-sim;
        unsigned dt=dv_work_us(d,std::min(250000u,due));
        sim+=dt;
        unsigned k=0;
        if(!sent)for(auto key:input)if(frames==key.first)k=key.second;
        if(!sent && selector_test && !strcmp(name,"selector") && frames%9==5)k=DV_NEXT;
        sent=true;
        dispatches=0;
        int result=dv_work(d,dt,k,selector_test?nullptr:&buffers[frames&1]);
        assert(result<DV_OFF);
        ++calls;
        fraction+=dt*32;
        if(fraction>=1000)dv_audio(d,fraction/1000,nullptr);
        fraction%=1000;
        wall+=4+uint64_t(dispatches)*ns/1000;
        if((result==DV_WAIT && (due-dt<250 || !dt) &&
            (!dv_wait_us(d) || wall-sim<dv_wait_us(d))) || wall>yield) {
            wall=(wall/1000+1)*1000;
            yield=wall+18000;
        }
        if(result!=DV_FRAME)continue;
        if(frames) {
            duration+=wall-previous;
            ++intervals;
            over+=wall-previous>55000;
            turns+=calls;
        }
        calls=0;previous=wall;
        ++frames;sent=false;
        if(walk && frames>=walk && frames%10==0) {
            int16_t xyz[DV_FIFO][3]={};
            for(int j=0;j<DV_FIFO;j++) {
                double t=j*6.283185307179586/double(DV_FIFO);
                xyz[j][1]=int(3000*std::sin(t+1));
                xyz[j][2]=8192+int(4000*std::sin(t));
            }
            dv_motion_live(d,xyz);
        }
    }
    assert(frames==end);
    if(save)assert(dv_save(d,save));
    auto stats=dv_stats(d);
    printf("%s %u frames, %u late, DAC gaps %u/%u\n",name,frames,over,
           stats.stream_gap[0],stats.stream_gap[1]);
    if(selector_test)printf("%s %.3f simulated FPS\n",name,(end-1)*1e6/(duration-start));
    late+=over;
    dv_close(d);
    for(auto &m:buffers)memset(m.tiles,0,sizeof m.tiles);
}
int main(int argc,char **argv) {
    assert(argc==3 || argc==4);rom=argv[1];ns=atoi(argv[2]);
    assert(ns && ns<=4000);
    char home[]="/tmp/ark-home-XXXXXX",viewer[]="/tmp/ark-view-XXXXXX",crim[]="/tmp/ark-mode-XXXXXX";
    char road[]="/tmp/ark-road-XXXXXX",lyn[]="/tmp/ark-foe-XXXXXX";
    for(char *p:{home,viewer,crim,road,lyn}){int fd=mkstemp(p);assert(fd>=0);close(fd);}
    selector_test=argc==4;
    run("boot",nullptr,165,{{100,DV_OK},{110,DV_OK},{120,DV_OK}},0,home);
    if(selector_test) {
        run("idle",home,195,{{5,DV_NEXT}});
        run("selector",home,701,{});
    } else {
        run("card",home,460,{{5,DV_NEXT},{35,DV_OK},{65,DV_OK},{125,DV_SLASH}});
        run("menu",home,250,{{5,DV_NEXT},{30,DV_NEXT},{50,DV_NEXT},{70,DV_NEXT},
                             {90,DV_NEXT},{110,DV_NEXT},{130,DV_NEXT},{150,DV_NEXT},{180,DV_OK},{210,DV_OK}},0,viewer);
        run("select",viewer,141,{{10,DV_NEXT},{30,DV_NEXT},{50,DV_NEXT},{70,DV_NEXT},
                             {90,DV_NEXT},{110,DV_NEXT}},0,crim);
        run("crimson",crim,1200,{{10,DV_OK}});
        run("area-2",home,2185,{{5,DV_NEXT},{30,DV_NEXT},{50,DV_NEXT},{75,DV_OK},
                              {110,DV_NEXT},{150,DV_OK},{190,DV_NEXT},{230,DV_OK},{270,DV_OK},{310,DV_OK}},370,road);
        run("encounter",road,1225,{{105,DV_BACK},{950,DV_BACK}},10,lyn);
        run("battle",lyn,1500,{{30,DV_OK},{80,DV_OK},{150,DV_OK},{235,DV_OK},{315,DV_OK},
                            {400,DV_OK},{505,DV_OK},{625,DV_OK},{730,DV_OK},{847,DV_OK},
                            {962,DV_OK},{1066,DV_OK},{1200,DV_OK},{1300,DV_OK}});
    }
    for(char *p:{home,viewer,crim,road,lyn})unlink(p);
    printf("synthetic %u ns, %u intervals, %.3f fps, %u late, %u worker turns\n",
           ns,intervals,intervals*1e6/duration,late,turns);
}
"""

root = Path(sys.argv[1]).resolve() / 'components' / 'dmc'
rom = Path(sys.argv[2]).resolve()
with tempfile.TemporaryDirectory() as target:
    out = Path(target)
    for name in ('digivice.cpp', 'digivice_cpu.inc'):
        source = (root / name).read_text()
        probes = [('pc=cpu.pc();\n            H op;', 'dispatches+=4;')] if name.endswith('cpp') else [
            ('const H op=code[ip-BOOT];', '++dispatches;'),
            ('U dest=(word>>9)&7;', 'if(word!=op || ip!=executed)++dispatches;')]
        for token, probe in probes:
            assert source.count(token) == 1
            source = source.replace(token, probe + token)
        (out / name).write_text(source)
    (out / 'probe.cpp').write_text(DRIVER)
    subprocess.run(['g++', '-std=c++20', '-O2', '-Wno-subobject-linkage', '-I', root,
                    '-I', root / 'compat', out / 'probe.cpp', root / 'isa/unsp_amalgam.cpp',
                    '-o', out / 'probe'],check=True)
    if sys.argv[4:] not in ([], ['--selector']):
        sys.exit('optional argument must be --selector')
    subprocess.run([out / 'probe',rom,sys.argv[3],*sys.argv[4:]],check=True)
