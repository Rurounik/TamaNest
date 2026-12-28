#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Check CMD routing, incremental paths and export isolation without IDF or USB."""
from contextlib import redirect_stdout
from io import StringIO
from pathlib import Path
from tempfile import TemporaryDirectory
from unittest.mock import patch
import sys

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root / 'amoled216'))
import tamanest as tn

def check(folder):
    for file in ('CMakeLists.txt', 'partitions.csv', 'sdkconfig.defaults',
                 'main/main.c', 'components/t18_core/r64_window.inc', 'bsp/test.c'):
        path = folder / file
        path.parent.mkdir(exist_ok=True, parents=True)
        path.write_bytes(b'example')
    tn.ROOT = folder
    tn.AMOLED = tn.Target('amoled216', 'AMOLED', 'tamanest', folder)
    tn.LCD = tn.Target('lcd154', 'LCD', 'tamanest_lcd154', folder / 'build/src154')
    boards = (tn.AMOLED, tn.LCD)
    for target in boards:
        target.export.parent.mkdir(exist_ok=True, parents=True)
        target.build.mkdir(exist_ok=True, parents=True)
        target.export.write_bytes(b'keep')
        target.merged.write_bytes(b'keep')
        (target.build / 'build.ninja').touch()
    actions = [('AMOLED', 'build_amoled', boards[:1]), ('LCD', 'build_lcd', boards[1:]),
               ('INCREMENTAL', 'build', boards)]
    calls = []
    def run(args, *, cwd, env, check):
        target = next(t for t in boards if t.source == cwd)
        assert check and env['IDF_TARGET']=='esp32s3'
        assert Path(args[args.index('-B')+1]) == target.build
        assert '-DTAMANEST_BOARD=' + target.board in args
        assert args[-1] == 'build' and 'Ninja' in args and 'fullclean' not in args
        assert (target.build / 'build.ninja').is_file()
        calls.append(target)
    def merge(target, image, table):
        target.merged.write_bytes(target.board.encode())
    with patch.object(tn,'active_sdk',return_value=folder), \
         patch.object(tn.subprocess,'run',run), \
         patch.object(tn,'validate_build',return_value=(b'app',b'table')), \
         patch.object(tn,'export_espconnect',merge), \
         patch.object(tn,'serial_api',side_effect=AssertionError('USB')):
        for name,action,selected in actions:
            script = (root / f'01_BUILD_{name}.cmd').read_bytes()
            assert b'call amoled216\\iniciar.cmd ' + action.encode() + b'\r\n' in script
            before = {t:(t.export.read_bytes(),t.merged.read_bytes()) for t in boards}
            calls.clear()
            tn.main(action)
            assert tuple(calls)==selected
            for t in boards:
                if t in selected:
                    assert t.export.read_bytes() == t.merged.read_bytes() == t.board.encode()
                else:
                    assert before[t] == (t.export.read_bytes(),t.merged.read_bytes())
            if tn.LCD in selected:
                dest = tn.LCD.source / 'components/t18_core/r64_window.inc'
                previous = dest.stat().st_mtime_ns
                tn.main(action)
                assert dest.stat().st_mtime_ns == previous
            else:
                assert not tn.LCD.source.exists()
        with patch.object(tn,'validate_build',side_effect=tn.Stop('injected error')):
            try:
                tn.main('build_lcd')
            except tn.Stop:
                pass
            else:
                raise AssertionError('failed compilation accepted')
        assert not tn.LCD.export.exists() and not tn.LCD.receipt.exists()
        assert tn.AMOLED.export.read_bytes()==b'amoled216'

if __name__ == '__main__':
    with TemporaryDirectory() as work, redirect_stdout(StringIO()):
        check(Path(work))
    print('AMOLED, LCD, both, incremental cache, export isolation and USB guard OK')
