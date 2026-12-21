#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Paired DMC/PenC test for Linux. See docs/TESTES_DigiNOW2.txt for inputs."""
import argparse
import itertools
import subprocess as sp
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from tempfile import TemporaryDirectory

here = Path(__file__).resolve().parent
main = here.parent / 'main'
core = here.parent / 'components/dmc'


def build(tmp):
    def run(*args):
        sp.run([str(i) for i in args], check=True, cwd=tmp)

    for name in ('esp_attr', 'esp_timer', 'esp_now', 'esp_log', 'esp_err', 'esp_heap_caps',
                 'esp_wifi', 'esp_random', 'freertos/FreeRTOS', 'freertos/task'):
        p = tmp / (name + '.h')
        p.parent.mkdir(exist_ok=True)
        p.touch()
    flags = ['-I', tmp, '-I', here, '-I', main, '-I', core, '-I', core / 'compat',
             '-Wall', '-Wextra', '-Werror', '-O2', '-Wno-unused-variable']
    for i, prefix in enumerate(('a', 'b')):
        run('gcc', '-std=gnu11', *flags, '-Wformat=2', '-DT18_PAIR', f'-DSIDE={i}',
            '-c', here / 'dmc_station.c', '-o', 'radio.o')
        names = sp.check_output(['nm', '-g', '--defined-only', '-j', tmp / 'radio.o'], text=True).split()
        mapping = tmp / (prefix + '.map')
        mapping.write_text(''.join(f'{n} {prefix}_{n}\n' for n in names))
        run('objcopy', '--redefine-syms', mapping, 'radio.o', prefix + '.o')
    run('gcc', '-std=gnu11', *flags, '-c', main / 'mix_air.c', '-o', 'air.o')
    run('g++', '-std=c++20', *flags, '-DDMC_TEST', '-DESP_PLATFORM', '-Wno-unused-parameter',
        '-Wno-unused-but-set-variable', '-Wno-sign-compare', '-Wno-subobject-linkage',
        '-fno-exceptions', '-fno-rtti', here / 'dmc_pair.cpp', core / 'gpce4.cpp',
        core / 'st7735.cpp', core / 'isa/unsp_amalgam.cpp', 'a.o', 'b.o', 'air.o', '-o', 'pair')
    return tmp / 'pair'


def images(folder, bios):
    for p in sorted(folder.iterdir()):
        if p.suffix.lower() == '.bin' and p.stat().st_size == 8388608:
            h = 2166136261
            with p.open('rb') as f:
                for b in f.read(65536):
                    h = ((h ^ b) * 16777619) & 0xffffffff
            yield h, (p.resolve(), bios.resolve())


def main_test(args, tmp):
    binary = build(tmp)
    dmc = dict(images(args.dmc, args.bios_dmc))
    pen = dict(images(args.penc, args.bios_penc))
    if len(dmc) != 8 or len(pen) != 9:
        raise ValueError('Expected the eight DMC and nine PenC originals, one image per edition.')
    all_games = {**dmc, **pen}

    def prepare(k):
        sp.run([binary, 'debug' if args.debug else 'prep', *all_games[k], tmp / str(k)], check=True)

    def test(case):
        scenario, a, b, *out = case
        cmd = [binary, scenario]
        for k, mode in (a, b):
            cmd.extend([*all_games[k], tmp / f'{k}.{mode}'])
        if out:
            out[0].mkdir(parents=True, exist_ok=True)
        sp.run(cmd + out, check=True)

    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        list(pool.map(prepare, all_games))
        d = [(key, 'battle') for key in all_games]
        p = [(key, 'pen') for key in pen]
        x = [(0x9cdb84c2, 'pen')]
        j = [(key, 'jog') for key in pen]
        matrix = [('test', a, b) for group in (d, p, x, j) for a, b in itertools.product(group, repeat=2)]
        list(pool.map(test, matrix))
        v1, v2 = (0xc0f1c9a2, 'battle'), (0xe05f1c5c, 'battle')
        nature = (0x9d67ab38, 'battle')
        p1, p6 = (nature[0], 'pen'), (0x004b3989, 'pen')
        extra = [(case, v1, nature) for case in ('clash', 'lag', 'cancel', 'reverse', 'late', 'expired', 'rejoin')]
        j1, j6 = (p1[0], 'jog'), (p6[0], 'jog')
        extra += [('clash', j1, j6), ('mismatch', j1, p6), ('cancel', j1, j6)]
        extra += [('clash', p1, p6), ('clash', x[0], x[0]), ('mismatch', v1, p1),
                  ('mismatch', x[0], p1), ('mismatch', x[0], v1)]
        for name, a, b in [('dd', v1, v2), ('dp', v1, nature), ('pp', p1, p6), ('xx', x[0], x[0]),
                           ('jj', j1, j6)]:
            extra.append(('clean', a, b, *([args.captures / name] if args.captures else [])))
        list(pool.map(test, extra))
        print(f'PASS {len(matrix)} ordered matches and {len(extra)} targeted cases')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    for option in ('--dmc', '--penc', '--bios-dmc', '--bios-penc'):
        parser.add_argument(option, type=Path, required=True)
    parser.add_argument('--debug', action='store_true', help='Use the native IDLE and STATUS commands and GROWTM editor')
    parser.add_argument('--captures', type=Path)
    parser.add_argument('--jobs', type=int, default=4)
    with TemporaryDirectory() as folder:
        main_test(parser.parse_args(), Path(folder))
