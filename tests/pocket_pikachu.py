# SPDX-License-Identifier: GPL-3.0-or-later
"""Linux host regression. Pass the 20 KiB Pocket Pikachu and 48 KiB Color files, in order.
Run with python3 tests/pocket_pikachu.py first.bin second.bin. Requires cc and nm.
"""
from pathlib import Path
import re
import subprocess
import sys
import tempfile

def run(main, tmp, roms):
    test = Path(__file__).with_suffix('.c').resolve()
    flags = ['cc', '-std=gnu17', '-DCLS_HOST', '-Wall', '-Wextra', '-Werror', '-O2', '-I', str(main)]
    subprocess.run([*flags, '-c', test, '-o', 'test.o'], check=True, cwd=tmp)
    # Link the real Classic dispatcher without the other machines or the ESP SDK.
    # Abort on any accidental dispatch into another device.
    imports = subprocess.check_output(['nm', '-u', 'test.o'], text=True, cwd=tmp)
    stubs = []
    for line in imports.splitlines():
        sym = line.split()[-1]
        if re.fullmatch(r'(devil|dp|dt|fl|figure|mini|pmm|tn|t7|v3|vintage)_[a-zA-Z0-9_]+', sym):
            stubs.append(f'void {sym}(void) {{ __builtin_trap(); }}')
        if sym == 'g_wram':
            stubs.append('unsigned char g_wram[8192];')
    (tmp / 'other_cores.c').write_text('\n'.join(stubs))
    subprocess.run([*flags, 'test.o', 'other_cores.c', str(main/'classic/splb20.c'), '-lm', '-o', 'check'], check=True, cwd=tmp)
    subprocess.run([tmp / 'check', *roms], check=True, cwd=tmp)

if __name__ == '__main__':
    if len(sys.argv) != 3:
        raise SystemExit(__doc__)
    with tempfile.TemporaryDirectory() as directory:
        run(Path(__file__).resolve().parents[1] / 'main', Path(directory),
            [Path(name).resolve(strict=True) for name in sys.argv[1:]])
