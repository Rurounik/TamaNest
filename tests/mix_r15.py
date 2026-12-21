"""Host regression. Supply personal uncompressed images on the command line."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import mix_local as ml

def mock_radio(folder,flags):
    if os.getenv('MIX_WORKERS'):
        if os.getenv('MIX_SAN'):
            raise ValueError('Use the direct stream tests for ASan. The driver replay switches stacks.')
        tests=ml.root/'tests'
        for name in ('esp_attr','esp_heap_caps','esp_now','esp_wifi','esp_random','esp_timer',
                     'esp_log','esp_err','freertos/FreeRTOS','freertos/task'):
            path=folder/(name+'.h')
            path.parent.mkdir(exist_ok=True)
            path.touch()
        files=[]
        for i in range(2):
            names=['digimon_now_poll','nest_now_poll','wifi_peer_prepare','mix_now_tx','mix_now_rx','mix_now_busy','mix_now_service',
                   'mix_now_shutdown','mix_now_reply_pending','station_poll','station_receive','station_check']
            f=folder/('station%d.c'%i)
            f.write_text('#define SIDE %d\n'%i+''.join('#define %s side%d_%s\n'%(n,i,n) for n in names)
                         +'#include "mix_worker.c"\n')
            files.append(f)
        return ['-I',tests,*files,ml.root/'main/mix_air.c',tests/'mix_workers.c']
    return [ml.root/'main/mix_air.c',ml.root/'tests/mix_air_radio.c']

def launch():
    with tempfile.TemporaryDirectory() as work:
        folder=Path(work)
        # Include the real firmware transactions, including the rejection and rollback paths.
        s=ml.src
        code=s[s.index('enum { EG_IDLE,'):s.index('#define T18_NAP_MS')]
        code+=ml.block('static void pts_job(void *a)')
        code+=ml.block('static bool mix_job_ok;')
        (folder/'grow.inc').write_text(code)
        flags=['-O1','-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie'] if os.getenv('MIX_SAN') else []
        test=ml.build(folder,'mix_r15.c',flags+mock_radio(folder,flags))
        subprocess.run([test],cwd=folder,check=True,timeout=10)
        for name in sys.argv[1:]:
            print(Path(name).name,flush=True)
            for arg in ['tools','pair','second','item','proposal']:
                subprocess.run([test,Path(name).resolve(),arg],cwd=folder,check=True,timeout=240)

if __name__=='__main__':
    launch()
