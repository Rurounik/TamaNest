"""Test the unmodified B path on both sides of simulated ESP-NOW sessions."""
from itertools import combinations
import os
from pathlib import Path
import subprocess as sp
import sys
from tempfile import TemporaryDirectory
import mix_local as ml
import mix_r15 as radio

def launch(images):
    with TemporaryDirectory() as tmp:
        folder=Path(tmp)
        src=ml.src
        (folder/'grow.inc').write_text(
            src[src.index('enum { EG_IDLE,'):src.index('#define T18_NAP_MS')]
            +ml.block('static void pts_job(void *a)')+ml.block('static bool mix_job_ok;'))
        test=ml.build(folder,'mix_r15.c',radio.mock_radio(folder,[]))
        def replay(a,b,keys,after=0,wire=2,loss=0,dup=0):
            print(a.name,b.name,keys,after,wire,loss,dup,flush=True)
            env=dict(os.environ,MIX_DELAY=str(after),MIX_PERIOD='1',MIX_TAP=str(keys),
                     MIX_WIRE=str(wire),MIX_LOSS=str(loss),MIX_DUP=str(dup))
            sp.run([test,a,'pair',b],cwd=folder,check=True,env=env,timeout=240)
        for keys in (1,2):
            for params in [(0,2,0,0),(3500,2,0,0),(2100,2,7,0),(0,5,11,21),(0,12,17,13)]:
                replay(images[0],images[0],keys,*params)
        for i,(a,b) in enumerate(combinations(images,2)):
            replay(a,b,1+i%2,0,2+2*(i%2))

if __name__=='__main__':
    if len(sys.argv)<2: sys.exit('Pass personal M!X images, 20th Anniversary first.')
    launch([Path(p).resolve() for p in sys.argv[1:]])
