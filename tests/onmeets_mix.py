"""Supply Fantasy Meets English and a local M!X image."""
from pathlib import Path
import sys,subprocess as sp,tempfile
import onmeets_pair as pair
import mix_local as ml

def build(d,arm):
    d.mkdir(exist_ok=True)
    pair.stubs(d/'hw')
    names=['digimon_now_poll','nest_now_poll','wifi_peer_prepare','mix_now_tx','mix_now_rx','mix_now_busy','mix_now_service',
           'mix_now_shutdown','mix_now_reply_pending','station_poll','station_receive','station_check']
    f=d/'radio.c'
    f.write_text('#define SIDE 1\n'+''.join('#define %s b_%s\n'%(n,n) for n in names)
                 +'#include "mix_worker.c"\nunsigned b_station_starts(void){return starts;}\n'
                 +'void b_station_quiet(void){station_check(1);}\n')
    return ml.build(d,'onmeets_mix.c',['-I',d/'hw','-I',ml.root/'tests',f,ml.root/'main/mix_air.c'],[arm,'-lm'])

if __name__=='__main__':
    with tempfile.TemporaryDirectory() as td:
        d=Path(td)
        pair.build(d)
        exe=build(d/'mix',d/'a.o')
        sp.run([exe,pair.local.check_rom(Path(sys.argv[1]).resolve()),Path(sys.argv[2]).resolve()],cwd=d/'mix',check=True,timeout=240)
