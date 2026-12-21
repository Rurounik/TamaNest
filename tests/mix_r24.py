"""Linux regression for the 20th Anniversary failure, with independent game clocks."""
import argparse
from pathlib import Path
import os
import subprocess as sp
from tempfile import TemporaryDirectory
import mix_local as ml
import mix_r15 as radio

def build(folder,prior=None):
    folder.mkdir()
    src=ml.src
    (folder/'grow.inc').write_text(
        src[src.index('enum { EG_IDLE,'):src.index('#define T18_NAP_MS')]
        +ml.block('static void pts_job(void *a)')+ml.block('static bool mix_job_ok;'))
    flags=['-DMIX_PRESSURE_TEST']
    if prior:
        flags.append('-DMIX_CONTROL_R23')
    return ml.build(folder,'mix_r15.c',flags+radio.mock_radio(folder,flags),
                    core_source=prior/'components/tama_core' if prior else None)

def replay(exe,image,a=0,b=0,tap=1,verify=False,mode='pair',impaired=False):
    env={k:v for k,v in os.environ.items() if not k.startswith('MIX_')}
    env.update(MIX_LOAD_A=str(a),MIX_LOAD_B=str(b),MIX_TAP=str(tap))
    if impaired:
        env.update(MIX_WIRE='3', MIX_LOSS='29', MIX_DUP='33')
    if verify:
        env['MIX_CHECK_PIXELS']='1'
    print(image.name,mode,'B',tap,'caps',a,b,'reference',verify,flush=True)
    run=sp.run([exe,image,mode],cwd=exe.parent,env=env,text=True,stdout=sp.PIPE,
               stderr=sp.STDOUT,timeout=240)
    print(run.stdout,flush=True)
    run.check_returncode()
    return run.stdout

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--r23',type=Path)
    p.add_argument('--all-activities', action='store_true',help='Also replay exchange, second activity and proposal')
    p.add_argument('images',nargs='+',type=Path,help='Supply 20th Anniversary first')
    opts=p.parse_args()
    images=[q.resolve() for q in opts.images]
    os.environ['MIX_WORKERS']='1'
    with TemporaryDirectory() as tmp:
        if opts.r23:
            old=build(Path(tmp)/'control',opts.r23.resolve())
            result=replay(old,images[0],2500,2500)
            assert 'TX=856 RX=245' in result, 'check the control image and R23 tree'
        exe=build(Path(tmp)/'r24')
        for image in images:
            def frames(verify):
                return [s for s in replay(exe,image,verify=verify).splitlines() if s.startswith('FRAME ')]
            accelerated=frames(False)
            assert accelerated and accelerated==frames(True)
            replay(exe,image,2500,2500)
            replay(exe,image,2100,4500,2,impaired=True)
            if opts.all_activities:
                for mode in ['second','item','proposal']:
                    replay(exe,image,2500,2500,mode=mode)
                    replay(exe,image,2100,4500,mode=mode,impaired=True)
        for a,b,tap in [(1500,1500,1),(1300,4500,2),(4500,1300,2),(2100,2100,1)]:
            replay(exe,images[0],a,b,tap)
    print('PASS M!X pressure and display replays')
if __name__=='__main__':
    main()
