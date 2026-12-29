# SPDX-License-Identifier: GPL-3.0-or-later
"""Repeat a D-3 or Digivice 25th input sequence under synthetic CPU load.
Linux with g++. Use the same ROM and cost on both checkouts.
python3 tests/digivice_r75_load.py . /path/to/own.bin 1700
Append "evolution" to run the menu and evolution routes from a fresh boot.
An optional final number after "evolution" sets the page read latency in us.
Example: python3 tests/digivice_r75_load.py . /path/to/own.bin 2200 evolution 6500
Run the same script on either tree. Use a 25th White or D-3 Color image.
Use -1 to compare video, audio and checkpoint digests under fixed slices.
Only the temporary checkout is instrumented. No writes to the input file.
"""
from pathlib import Path
import subprocess
import sys
import tempfile

DRIVER = r"""
static unsigned dispatches;
#include <cassert>
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <ctime>
#include <cmath>
#include <string>
#include "digivice_test_rom.h"
#include "digivice.cpp"
static uint32_t pcm;
static void audio(int16_t v){pcm=(pcm+uint16_t(v))*16777619;}
static FastMemory scratch;
int main(int argc,char**argv){
 const char*why=nullptr;auto fp=test_fingerprint(argv[1]);
 auto d=dv_open_fast(argv[1],fp,&why,&scratch,sizeof(scratch));assert(d);
 int ns=atoi(argv[2]);assert(ns==-1 || (ns>0 && ns<=4000));
 const bool evolution=argc>4 && std::string(argv[4])=="evolution";
 unsigned page_us=argc>5?unsigned(atoi(argv[5])):0;
 assert(page_us<=50000);
 unsigned prev_reads=0;
 const bool white=d->model==DV_25;
 assert(!evolution || white || d->model==DV_D3);
 const unsigned menu=white?187:167,select=white?397:330,play=white?608:465;
 const unsigned end=evolution?(white?1050:1260):2450;
 uint64_t work=0;
 dv_square(d,true);
 unsigned frac=0,calls=0,late=0,f=0,motion=0;uint64_t wall=0,sim=0,start=0,prev=0,yield=18000; unsigned first=0,checksum=0,over100=0,peak=0;
 int prevkey=-1;clock_t t=clock();
 for(;f<end;){
  unsigned due=wall-sim,dt=ns<0?dv_work_us(d,1000):dv_work_us(d,std::min(250000u,due));
  unsigned key=0;
  if(prevkey!=(int)f){
   // Navigate, then alternate buttons and inject a motion FIFO.
   if(f==100||f==110||f==120)key=DV_OK;
   if(!evolution) {
     if(f>165 && f<885 && f%9==5)key=DV_NEXT;
     if(f>=885 && f%41==1)key=f%492<92?DV_BACK:f%492<164?DV_NEXT:DV_OK;
   } else if(white) {
     if(f==186 || f==397 || f==434 || f==608)key=DV_OK;
     if((f>=267 && f<=372 && (f-267)%35==0) || f==557 || f==585)key=DV_NEXT;
   } else {
     if(f==330 || f==372 || f==465)key=DV_OK;
     if((f>=167 && f<=320 && (f-167)%9==0) || f==417 || f==442)key=DV_NEXT;
   }
   prevkey=f;
  }
  dispatches=0;
  int result=ns<0?dv_run(d,dt,key,4096):dv_work(d,dt,key,nullptr);
  ++calls;work+=dispatches;
  if(result>=DV_OFF||calls>3000000){fprintf(stderr,"err %d f %d pc %x\n",result,f,d->cpu.pc());return 1;}
  frac+=dt*32; if(frac>=1000)dv_audio(d,frac/1000,audio);frac%=1000;sim+=dt;
  // Each demand or speculative page costs the same. This synthetic
  // model cannot reproduce actual bus, decoder or cache contention.
  if(ns>=0) {
   wall+=4+uint64_t(dispatches)*ns/1000+(d->reads-prev_reads)*page_us;
   prev_reads=d->reads;
#ifdef TEST_PREFETCH
   if(page_us && result==DV_WAIT && dt && due-dt<250 && wall<yield &&
      !key && dv_prefetch(d,wall-sim)) {
     wall+=page_us;d->warm_peak=d->warm_avg=page_us;
   }
#endif
   if((result==DV_WAIT && (due-dt<250 || !dt) && (!dv_wait_us(d)||wall-sim<dv_wait_us(d)))||wall>yield){
    wall=(wall/1000+1)*1000;yield=wall+18000;
   }
  }else wall=sim;
  if(result!=DV_FRAME)continue;
  checksum=(checksum+fnv(dv_display(d),32768))*16777619;
  if(!evolution && f>970 && f%10==0){
   int16_t xyz[DV_FIFO][3]={};for(int j=0;j<DV_FIFO;j++){double t=j*6.283185307179586/double(DV_FIFO); xyz[j][1]=int(3000*std::sin(t+1));xyz[j][2]=8192+int(4000*std::sin(t));}
   motion+=dv_motion_live(d,xyz);
  }
  if(f==first)start=wall;else {late+=wall-prev>55000;over100+=wall-prev>100000;peak=std::max(peak,unsigned(wall-prev));}
  prev=wall;++f;
  if((evolution?(f==menu||f==select||f==play):(f==165||f==885))||f==end){
   if(evolution)printf("%s %u frames, %llu weighted dispatches, %u intervals >55ms\n",
       first==menu?"Menu":first==play?"Evolution":first==select?"Selection":"Boot",
       f-first,(unsigned long long)work,late);
   work=0;
   auto stats=dv_stats(d);auto tm=dv_timing(d);
   printf("%s %d %d %.4f %d %d max %d ticks %d/%d turns %d mot %d DAC %d/%d hash %08x PCM %08x time %ld\n",dv_title(d->model,d->edition),ns,f,(f-first-1)*1e6/(wall-start),late,over100,peak,tm.periods,tm.repaid_ticks,calls,motion,stats.stream_gap[0],stats.stream_gap[1],checksum,pcm,clock()-t);
   fflush(stdout);
   first=f;late=peak=over100=0; t=clock();
  }
 }
 assert(f==end);
 if(page_us && ns>=0) printf("SD synchronous %u pages at %u us each\n",d->reads,page_us);
 if(ns<0)assert(dv_save(d,argv[3]));
 dv_close(d);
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
    prefetch = "dv_prefetch(" in (root / "digivice.h").read_text()
    (out / 'probe.cpp').write_text(("#define TEST_PREFETCH 1\n" if prefetch else "") + DRIVER)
    subprocess.run(['g++', '-std=c++20', '-O2', '-DDV_DIRECT_IO', '-Wno-subobject-linkage', '-I', root,
                    '-I', root / 'compat', '-I', root.parent.parent / 'tests',
                    out / 'probe.cpp', root / 'isa/unsp_amalgam.cpp',
                    '-o', out / 'probe'],check=True)
    checkpoint = out / 'fixed.sav'
    subprocess.run([out / 'probe',rom,sys.argv[3],checkpoint,*sys.argv[4:]],check=True)
    if checkpoint.exists():
        from hashlib import sha256
        print('checkpoint', sha256(checkpoint.read_bytes()).hexdigest())
