"""Compare two source trees with the same guest state, inputs and clock.
Usage: python3 tests/onmeets_day.py --r16 /path/to/R16 fantasy.bin wonder.bin
Only user-provided images are accepted. No saves or frames leave the temp directory.
"""
import argparse
from pathlib import Path
import shutil
from statistics import mean
import subprocess as sp
import sys
from tempfile import TemporaryDirectory
import onmeets_local as local
from mix_local import root

def compile_guest(tree, folder, verify):
    folder.mkdir()
    # Use the worker, PCM and EZTOOLS extraction belonging to that release.
    code = ("import sys,pathlib;sys.path.insert(0,sys.argv[1]);import onmeets_local as m;"
            "d=pathlib.Path(sys.argv[2]);m.prepare(d);"
            "m.build(d) if sys.argv[3]=='prepare' else None")
    sp.run([sys.executable,'-B','-c',code,tree/'tests',folder,
            'run' if verify else 'prepare'],check=True)
    core=tree/'components/t18_core'
    # Count ordinary Thumb fetches separately from native routines and the
    # single-step oracle. This is a workload metric, not time on a board.
    s=(core/'t18cpu.c').read_text()
    fetch='        op = *(const uint16_t *)(fhb + pc);'
    assert s.count(fetch)==1
    (folder/'cpu.c').write_text('unsigned long long day_thumb;\n'+
        s.replace(fetch,'        day_thumb++;\n'+fetch))
    shutil.copy(root/'tests/onmeets_day.c',folder)
    flags=['-DT18_VERIFY_LABEL','-DT18_VERIFY_POLL','-DT18_WG_VERIFY'] if verify else []
    sp.run(['gcc','-std=gnu11','-O3','-include','stdio.h','-Werror=implicit-function-declaration',
            *flags,*['-DT18_'+f for f in local.flags.split()],'-I',core,'-I',tree/'main',
            '-I',tree/'tests','-I',folder,folder/'onmeets_day.c',folder/'cpu.c',
            '-lm','-o',folder/'day'],check=True)

def replay(folder,work,rom):
    results={}
    for scene in ['room','keys']:
        res=sp.check_output([folder/'day',rom,scene,folder/'views'],cwd=work,text=True,timeout=180)
        for line in res.splitlines():
            name,*v=line.split()
            if name=='checks':
                print(folder.name,scene,'verified labels, partial polls, polling cycles',*v)
            elif name in ('icon','meal','steady','eating') or (name=='room' and scene=='keys'):
                results.setdefault(name,[]).append(tuple(map(int,v)))
    assert len(results['icon'])==12 and len(results['meal'])==3
    assert all(r[2]>0 for k in ('icon','meal') for r in results[k])
    return results

def run(rom,d):
    print(rom.name,flush=True)
    work=d/'run'
    with TemporaryDirectory(dir=work) as w:
        sp.run([d/'R16/onmeets',rom,'fast'],cwd=w,check=True,timeout=180,stdout=sp.DEVNULL)
        old,new=[replay(d/r,w,rom) for r in ('R16','R22')]
        icons=(d/'R16/views').read_bytes()[:12*128*128*2]
        for gap in (160,200,250,320):
            sp.run([d/'R22/day',rom,str(gap),d/'rapid'],cwd=w,
                   stdout=sp.DEVNULL,check=True,timeout=120)
            assert (d/'rapid').read_bytes()==icons
            print('R22 at',gap,'ms between taps, all 12 screens match')
    a,b=[(d/r/'views').read_bytes() for r in ('R16','R22')]
    assert len(a)==15*128*128*2 and a==b
    print('All 15 final screens match byte for byte.')
    for k in ('room','steady','icon','meal','eating'):
        for ver,s in [('R16',old[k]),('R22',new[k])]:
            print(k,ver,'changes',sum(x[0] for x in s),'first ms',s[0][1],
                  'mean last ms',round(mean(x[2] for x in s),2),'max last ms',max(x[2] for x in s),
                  'Thumb fetches',sum(x[3] for x in s))
    assert sum(x[2] for x in new['icon']) < sum(x[2] for x in old['icon'])
    assert new['steady'][0][3] < old['steady'][0][3]
    assert old['eating'][0][0] == new['eating'][0][0]

if __name__=='__main__':
    ap=argparse.ArgumentParser()
    ap.add_argument('--r16',required=True,type=Path)
    ap.add_argument('images',nargs='+',type=Path)
    args=ap.parse_args()
    with TemporaryDirectory() as t:
        d=Path(t)
        (d/'run').mkdir()
        compile_guest(args.r16.resolve(),d/'R16',False)
        compile_guest(root,d/'R22',True)
        for path in args.images:
            run(local.check_rom(path.resolve()),d)
