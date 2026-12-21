"""Linux host test. Pass your own .bin files to run each guest. No ROM bytes in the test."""
from pathlib import Path
import os
import shutil
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[1]
src = (root / "main/main.c").read_text()

def block(start, end="\n}"):
    pos = src.index(start)
    return src[pos:src.index(end, pos) + len(end)] + "\n"

def build(folder, driver="mix_local.c", extra=(), libs=(), core_source=None):
    # Use the launcher's actual model selection, paging and snapshot code.
    code = block('static void str_lower(', 'else rom_name_guess(file, out, n);\n}')
    code = code.replace('"/sdcard/saves/rom_index.bin"', '"index.tmp"')
    code += block('static uint32_t rs_fnv(const uint8_t *p, size_t n)\n{')
    code += block('static const char *rom_folder_of(const char *file)\n{')
    code += block('static uint8_t *pg_page(uint32_t k)')
    code += block('static inline bool pg_block(', 'static int pg_evict(Emu *e)').split('static int pg_evict')[0]
    code += block('static int pg_evict(Emu *e)')
    code += block('static void snap_capture(void)')
    code += block('static void snap_restore(Emu *e, const uint8_t *snap)')
    (folder/'launcher.inc').write_text('#include "dmc.h"\n' + code)
    # The ROM index calls the DMC edition lookup even in the M!X launcher.
    # Link the real lookup and discard unused emulator sections.
    dmc = root / 'components/dmc'
    lookup = folder / 'dmc.o'
    subprocess.run(['g++', '-std=c++20', '-O2', '-fno-exceptions', '-fno-rtti',
                    '-ffunction-sections', '-fdata-sections', '-I', dmc / 'compat',
                    '-c', dmc / 'dmc.cpp', '-o', lookup], check=True)
    d = folder/'core'
    shutil.copytree(core_source or root/'components/tama_core', d)
    (d/'esp_attr.h').write_text('#define EXT_RAM_BSS_ATTR\n#define IRAM_ATTR\n')
    (d/'esp_cpu.h').write_text('#define esp_cpu_get_cycle_count() 0u\n')
    # Only replace Xtensa profiling instructions in this disposable host copy.
    p = d / 'tc_hle.c'
    s = p.read_text()
    for n in ('h0','h1'):
        s = s.replace(f'__asm__ volatile("rsr.ccount %0" : "=a"({n}));', f'{n} = 0;')
    p.write_text(s)
    exe = folder / 'check'
    subprocess.run(['gcc','-std=gnu11','-O3','-DTC_HOST','-DRTC_MS','-Wno-attributes',
                    '-I',str(folder),'-I',str(d),'-I',str(d/'tn4u'),
                    '-I',str(root/'main'),'-I',dmc,lookup,'-Wl,--gc-sections',*extra,root/'tests'/driver,d/'tc_all.c', *sorted((d/'tn4u').glob('*.c')),
                    *libs,'-o',exe],check=True)
    return exe

if __name__ == '__main__':
    with tempfile.TemporaryDirectory() as tmp:
        td = Path(tmp)
        test = build(td)
        subprocess.run([test],cwd=td,check=True,timeout=20)
        for name in sys.argv[1:]:
            # A neutral name makes accidental filename recognition impossible.
            shutil.copyfile(name,td/'guest.bin')
            def run(env):
                out = subprocess.check_output([test, 'guest.bin'],cwd=td,env=env,timeout=90,text=True)
                print(out,end='',flush=True)
                return next(line for line in out.splitlines() if line.startswith('CHECK '))
            fast = run({k:v for k,v in os.environ.items() if k != 'MIX_VERIFY'})
            if os.getenv('MIX_VERIFY'):
                reference = run(os.environ)
                if fast != reference:
                    raise RuntimeError(f'Frame or tone mismatch: {fast} vs {reference}')
