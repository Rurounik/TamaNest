"""Compile the firmware radio worker with a deterministic ESP-IDF/RTOS double."""
from pathlib import Path
from tempfile import TemporaryDirectory
import subprocess as sp
import os

root=Path(__file__).resolve().parents[1]
src=(root/"main/main.c").read_text()
uart=src[src.index('bool mix_guard=false;'):src.index('if (mix_pet) ezgrow_stop();')]
assert 'want=mix_keys;' in uart and 'mix_now_service(uart,!mix_loan_pending,now);' in uart
assert 't18ble_' not in uart and 'tc_mix_ir_grace' not in src
assert 'mix_now_tx' in uart and 'mix_now_rx' in uart
assert 'mix_uart_live ? MIX_LINK_LAG_NS' in uart
assert 'tc_mix_reply_pending=uart && mix_now_reply_pending();' in uart
assert 't18ble_mix' not in (root/'main/t18_ble.c').read_text()
with TemporaryDirectory() as d:
    folder=Path(d)
    for name in ('esp_attr','esp_heap_caps','esp_now','esp_wifi','esp_random','esp_timer',
                 'esp_log','esp_err','freertos/FreeRTOS','freertos/task'):
        path=folder/(name+'.h')
        path.parent.mkdir(exist_ok=True)
        path.touch()
    flags=['-std=gnu11','-O2','-Wall','-Wextra','-Werror','-Wformat=2']
    if os.getenv('MIX_SAN'):
        flags+=['-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie']
    for src in ['mix_now_test.c','mix_air_test.c']:
        exe=folder/'check'
        sp.run(['gcc',*flags,'-I',folder,'-I',root/'main',root/'tests'/src,
                root/'main/mix_air.c','-o',exe],check=True)
        sp.run([exe],check=True,cwd=folder,timeout=20)
