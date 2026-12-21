"""Replay Item Trade and marriage with disposable saves. Pass personal ROMs only."""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from tempfile import TemporaryDirectory
import argparse
import hashlib
import os
import subprocess as sp

import onmeets_pair as pair

HERE = Path(__file__).resolve().parent
IMAGES = {
    'sanrio': '5b96fc446202ce65dc918f60f711a78c259fa3d5ddf1e90fa772ecb4f6cabda1',
    'sanrio_jp': '43479ce1253f4ae6c8f3c25fce9f0d091e3a6c2400a68e707208e90334be3ce7',
    'fantasy': 'c4748cced46ab794162084787fdca44e21e7259c66cfa0123c75e593397f721d',
    'wonder': '546ddceb215eb70ffc983abb73a8ee5c7f4912671b5761963f7df6f5ba6aa7d5',
    'fairy': 'a10b5d827123b5959e7af33b177f7324cd00685f6c955c7e6ad95557ca68fa10',
    'magic': '0be297694ea52d39bd96452ce352c1e78ae7db7e9df2035717211f663c0539d2',
}
# Reviewed 128 x 128 RGB565 frames. A single BALL has no scroll arrow.
BALL_ONLY = '248632f888d63486fb1fca268f0a5ffcbf332834aa5893396bbfdf74e7017c71'
BALL_FIRST = 'ca84c42a22ddfb0b3e58c06937c3e6c4666e4aa1406d3f928310f19f72bb8d0d'
ONE = {
    'scooter': 'd5eaab8f184c76d78d63bc978691fa023127e56219eebe39807dd04f49bc05e2',
    'vr': '6dafd28b0e89b4935bd4afaef91bac4f5143935bf5560f6592eeaca9cb055182',
}
JP = {
    'ball': 'fe4e9904243bb667e431c0ebe0cfe4e3041370618ed23f450ce6415c93112564',
    'first': 'c0e7683f580afd0c84a8500197d0e93b67e3f9ebbe8918830f971f26e301d890',
    'scooter': '943abc71a81682dde832f0c240b130043fb979818153b00d6fa6fe8aab786d9b',
    'vr': 'e71ff2151cec713e7ebccb00cb658757bf1d37ae953401cdcbaad6e847750158',
}
# R25 GEN 2 profile frames, one per device and initiator.
GEN2 = {
    'fantasy': ('4ff7e9ee3e9eef332d2d6ac449f515be54a39a15affc0c5c81140bb031f3e683',
                'f65f54ba677d8acf8c8e73b7e11a55f23c8637aea4b8195a4ff134fc4a4b4d40'),
    'wonder': ('480276981250f5204a56c6e4adc7e821fc5b81eb8af66f154c15010cc9e42e3b',
               '18af3e4f13ecae8ce24da43ee00b17cd247d29feac2089d4b4e63c687c4bc597'),
}

def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def build(work):
    pair.build(work)
    exe = work/'verify'
    main = HERE.parent/'main'
    sp.run(['gcc', '-std=gnu11', '-O3', '-Wall', '-Wextra', '-Werror', '-I', main,
            HERE/'onmeets_gifts.c', main/'mix_air.c', work/'a.o', work/'b.o',
            '-lm', '-o', exe], check=True)
    return exe

def inventory(d, item, returned, jp):
    sender, receiver = 'RL' if returned else 'LR'
    for n in range(4):
        for side, ref in [(sender, BALL_ONLY), (receiver, ONE[item] if n%2 else BALL_FIRST)]:
            if jp and side == 'R':
                ref = JP['ball'] if side == sender else JP[item if n%2 else 'first']
            img = d/f'{side}-{n:02d}.raw'
            if digest(img) != ref:
                raise AssertionError(f'{d.name} wrong inventory {side} page {n}')

def run(job, work, exe, roms):
    a, b, item, initiator = job
    d = work/'-'.join(job)
    d.mkdir()
    env = {k:v for k,v in os.environ.items() if not k.startswith('NEST_')}
    env['NEST_CAPTURE'] = '1'
    trace = []
    def call(action):
        # Inventory must be produced by the new process, never by earlier captures.
        for f in d.glob('*.raw'):
            f.unlink()
        p = sp.run([exe, roms[a], roms[b], action], cwd=d, env=env, timeout=300,
                   stdout=sp.PIPE, stderr=sp.STDOUT, text=True)
        if p.returncode:
            raise RuntimeError(f'{d.name} {action}\n{p.stdout[-800:]}')
        trace.extend(line for line in p.stdout.splitlines() if line.startswith('UART '))
    if item == 'marry':
        call('seed')
        if initiator == 'wonder':
            call('prepare')
            call('wedding')
        else:
            call('adult')
        call('reload')
        for side, wanted in zip('LR', GEN2[initiator]):
            if digest(d/f'{side}-00.raw') != wanted:
                raise AssertionError(f'{d.name} GEN 2 {side}')
        result = 'GEN 2 on both'
    else:
        cmd = 'gift' + ('-vr' if item == 'vr' else '')
        cmd += '-on' if a in ('fairy','magic') else ''
        call(cmd + ('-other' if initiator == 'receiver' else ''))
        call('inventory')
        inventory(d, item, False, b == 'sanrio_jp')
        result = 'sender 0, receiver 1'
        if a != b and initiator == 'sender':
            call('return')
            call('inventory')
            inventory(d, item, True, b == 'sanrio_jp')
            result += ' / returned 1,0'
    print(d.name, result, *trace, sep=' | ', flush=True)

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('fantasy', type=Path)
    parser.add_argument('wonder', type=Path)
    for name in ('fairy', 'magic', 'sanrio', 'sanrio_jp'):
        parser.add_argument('--'+name.replace('_','-'), type=Path)
    parser.add_argument('-j', type=int, default=3)
    args = parser.parse_args()
    roms = {k:getattr(args,k).resolve() for k in IMAGES if getattr(args,k)}
    for name, path in roms.items():
        if digest(path) != IMAGES[name]:
            parser.error(f'Check {name}. The scripted key timings match only the listed editions.')
    jobs = [('fantasy','wonder','marry',key) for key in GEN2]
    for item in ONE:
        for key in ('sender','receiver'):
            jobs.extend([(a,b,item,key) for a,b in [('fantasy','wonder'),('wonder','fantasy')]])
        jobs.extend((k,k,item,'sender') for k in ('fantasy','wonder'))
        for name in ('fairy','magic'):
            if name in roms:
                jobs.extend([(name,'fantasy',item,'sender'),('fantasy',name,item,'sender')])
        # Sanrio's shop has different stock. Receive each item, reopen and send it back.
        for name in ('sanrio', 'sanrio_jp'):
            if name in roms:
                jobs.append(('wonder', name, item, 'sender'))
        if 'sanrio' in roms:
            jobs.append(('fantasy', 'sanrio', item, 'sender'))
    with TemporaryDirectory() as tmp:
        work = Path(tmp).resolve()
        exe = build(work)
        with ThreadPoolExecutor(max_workers=args.j) as pool:
            futures = [pool.submit(run,job,work,exe,roms) for job in jobs]
            for future in futures:
                future.result()
    if any(digest(p) != IMAGES[k] for k,p in roms.items()):
        raise AssertionError('ROM changed')
    print(f'PASS {len(jobs)} scenarios, ROM files unchanged.')

if __name__ == '__main__':
    main()
