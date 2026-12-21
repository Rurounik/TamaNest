"""Real T18 UART, SPI and radio tasks. Only platform interfaces are simulated."""
import subprocess as sp
import sys
from pathlib import Path
from tempfile import TemporaryDirectory
import onmeets_local as local
import mix_local as ml

def stubs(d):
    d.mkdir(exist_ok=True)
    for n in ['esp_attr','esp_timer','esp_now','esp_log','esp_err','esp_heap_caps','esp_wifi',
              'esp_random','freertos/FreeRTOS','freertos/task','nimble/nimble_port',
              'nimble/nimble_port_freertos','services/gap/ble_svc_gap','services/gatt/ble_svc_gatt']:
        f=d/(n+'.h')
        f.parent.mkdir(exist_ok=True,parents=True)
        f.write_text('#define EXT_RAM_BSS_ATTR\n' if n=='esp_attr' else '')

def build(d):
    main=ml.root/'main'
    tests=ml.root/'tests'
    core=ml.root/'components/t18_core'
    mock=tests/'nest_ir_mock'
    local.prepare(d)
    hw=d/'hw'
    stubs(hw)
    common=['gcc','-std=gnu11','-O3','-include','stdio.h','-I',core,'-I',main,'-I',tests,'-Werror=implicit-function-declaration']
    objs=[]
    for path in [tests/'onmeets_peer.c',core/'t18cpu.c',tests/'onmeets_bridge.c',tests/'mix_bridge.c']:
        obj=d/(path.stem+'.o')
        inc=['-I',mock,'-I',hw,'-Wall','-Wextra','-Werror','-Wformat=2'] if path.name in ('onmeets_bridge.c','mix_bridge.c') else ['-I',d]
        sp.run([*common,*inc,*['-DT18_'+f for f in local.flags.split()],'-c',path,'-o',obj],check=True)
        objs.append(obj)
    for i,prefix in enumerate(('a','b')):
        worker=d/'radio.o'
        sp.run([*common,'-I',hw,'-DT18_PAIR',f'-DSIDE={i}','-c',tests/'mix_worker.c','-o',worker],check=True)
        bundle=d/'one.o'
        sp.run(['ld','-r',*objs,worker,'-o',bundle],check=True)
        names=sp.check_output(['nm','-g','--defined-only','-j',bundle],text=True).split()
        mapping=d/(prefix+'.map')
        mapping.write_text(''.join(f'{n} {prefix}_{n}\n' for n in names))
        sp.run(['objcopy','--redefine-syms',mapping,bundle,d/(prefix+'.o')],check=True)
    exe=d/'dual'
    sp.run([*common,tests/'onmeets_pair.c',main/'mix_air.c',d/'a.o',d/'b.o','-lm','-o',exe],check=True)
    return exe

if __name__=='__main__':
    if len(sys.argv)<3:sys.exit('Pass two local 8 MiB Fantasy English or Wonder Garden images and optionally an activity.')
    with TemporaryDirectory() as folder:
        d=Path(folder)
        sp.run([build(d),*[local.check_rom(Path(n).resolve()) for n in sys.argv[1:3]],*sys.argv[3:]],check=True,cwd=d,timeout=240)
