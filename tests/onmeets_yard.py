"""Repeat B inside a controlled 40 Hz guest. No commercial data is bundled."""
from pathlib import Path
from tempfile import TemporaryDirectory
import argparse, hashlib
from mix_pcm import prepare_pcm
import subprocess as sp
from onmeets_day import compile_guest, local, root

def replay(d, version, rom, gap):
    frames=d/'views'
    log=sp.check_output([d/version/'day',rom,'pages'+str(gap),frames],
                         cwd=d,text=True,timeout=180)
    rows=[tuple(map(int,s.split()[1:])) for s in log.splitlines() if s.startswith('page ')]
    if version=='R22':
        pixels,special,fills,colors=next(tuple(map(int,s.split()[1:])) for s in log.splitlines() if s.startswith('WG '))
        print('pixel checks',pixels,'special',special,'fills',fills,'RGB checks',colors)
    if gap==1800:
        counts=[int(s.split()[1]) for s in log.splitlines() if s.startswith('first200 ')]
        assert len(counts)==3
        print(version,'Thumb fetches in first 200 ms (yard, clock, home)',*counts)
    size=128*128*2
    data=frames.read_bytes()
    assert len(rows)==(3 if gap in (0,1800) else 12) and len(data)==size*len(rows)
    images=[data[i:i+size] for i in range(0,len(data),size)]
    if version=='R22' and gap:
        assert all(40<=t<=140 for t,c in rows),rows
        print(version,gap,'ms between taps, verified polls and cycles',log.split('checks ')[-1].strip())
    return rows,images

def sound(rom,d):
    # Exercise the real DAC loop against the real sequencer. Only the
    # producer is slowed. No simulated interruption of the audio task.
    stage=d/'audio'
    stage.mkdir(exist_ok=True)
    local.prepare(stage)
    prepare_pcm(stage,15300)
    exe=stage/'chime'
    core=root/'components/t18_core'
    sp.run(['gcc','-std=gnu11','-O3','-include','stdio.h','-Werror=implicit-function-declaration',
            *['-DT18_'+f for f in local.flags.split()],'-I',core,'-I',root/'main',
            '-I',root/'tests','-I',stage,root/'tests/onmeets_chime.c',core/'t18cpu.c',
            '-lm','-o',exe],check=True)
    for mode in (0,1,2):
        for factor in (1,2,4):
            sp.run([exe,rom,d/'child.sav',str(factor),str(mode)],cwd=stage,check=True,timeout=90)

def run(rom,d):
    if hashlib.sha256(rom.read_bytes()).hexdigest()!='546ddceb215eb70ffc983abb73a8ee5c7f4912671b5761963f7df6f5ba6aa7d5':
        raise SystemExit('Please use the original Wonder Garden image.')
    print(rom.name,flush=True)
    sp.run([d/'R22/day',rom,'seed','unused'],cwd=d,check=True,timeout=240,stdout=sp.DEVNULL)
    slow,ref=replay(d,'R17',rom,1800)
    fast,views=replay(d,'R22',rom,1800)
    assert ref==views
    for i,k in enumerate(['yard','clock','home']):
        print(k,'R17 / R22 guest ms',slow[i][0],fast[i][0],
              'Thumb fetches in 1800 ms',slow[i][1],fast[i][1])
    assert fast[0][0]<slow[0][0] and fast[2][0]<slow[2][0] and fast[1][1]<slow[1][1]
    print('All three destination frames identical to R17')
    base0=replay(d,'R17',rom,0)
    new0=replay(d,'R22',rom,0)
    assert base0[1]==new0[1]
    print('FAST MENUS off, same three destination frames')
    for gap in [180,240,320,400,550]:
        rows,images=replay(d,'R22',rom,gap)
        for i,x in enumerate(images):
            # Compare backgrounds to allow native pet motion and clock hands.
            diffs=[sum(a!=b for a,b in zip(x,y)) for y in ref]
            assert diffs.index(min(diffs))==i%3, (i,diffs)
        print(len(rows),'correct pages. First destination picture at',
              min(t for t,c in rows),'to',max(t for t,c in rows),'guest ms')

    sound(rom,d)

if __name__=='__main__':
    ap=argparse.ArgumentParser()
    ap.add_argument('--r17',required=True,type=Path)
    ap.add_argument('images',nargs='+',type=Path)
    args=ap.parse_args()
    with TemporaryDirectory() as folder:
        d=Path(folder)
        compile_guest(args.r17.resolve(),d/'R17',False)
        compile_guest(root,d/'R22',True)
        for path in args.images:
            run(local.check_rom(path.resolve()),d)
