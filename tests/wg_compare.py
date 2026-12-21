"""Repeat B with the same save on R19 and R22. Only guest milliseconds.
python3 -B tests/wg_compare.py --r19 ../r19 Wondergarden.bin
"""
import argparse
from pathlib import Path
from statistics import median,mean
from tempfile import TemporaryDirectory
import subprocess
from onmeets_day import compile_guest,local,root

def measure(r19,image,work):
    for label,tree in (('R19',r19),('R22',root)):
        compile_guest(tree,work/label,False)
    def call(label,mode):
        return subprocess.check_output([work/label/'day',image,mode,work/'frames'],
            cwd=work,text=True,timeout=240)
    call('R19','seed')
    for label in ('R19','R22'):
        rows=[]
        for interval in (180,240,320,400,550,1800):
            out=call(label,'pages'+str(interval))
            group=[list(map(int,s.split()[1:])) for s in out.splitlines() if s.startswith('event ')]
            assert len(group)==(3 if interval==1800 else 12)
            assert all(0<a<=b<=interval for a,b,_,_,_ in group)
            print(label,interval,'destination',[x[1] for x in group],
                'earlier changes',sum(x[2] for x in group))
            if interval!=1800:
                rows.extend(group)
            else:
                frame=(work/'frames').read_bytes()
                if label=='R19':
                    baseline=frame
                else:
                    assert baseline==frame
                    print('3/3 at 1800 ms match R19 byte for byte')
        selected,ready,old,thumb,total=map(list,zip(*rows))
        print(label,'60 taps, guest ms: select',min(selected),max(selected),
              'ready min/median/max',min(ready),median(ready),max(ready),'earlier changes',sum(old),
              'mean Thumb fetches to page',round(mean(thumb)), 'mean per interval',round(mean(total)))
        if label=='R22':
            assert not sum(old)

if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('--r19',type=Path,required=True)
    p.add_argument('rom',type=Path)
    args=p.parse_args()
    with TemporaryDirectory() as tmp:
        measure(args.r19.resolve(),local.check_rom(args.rom.resolve()),Path(tmp))
