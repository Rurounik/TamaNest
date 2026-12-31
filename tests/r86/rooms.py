# SPDX-License-Identifier: GPL-3.0-or-later
"""Small production smoke test using only synthetic game packets and our own seats."""
import re
import time
from websockets.exceptions import InvalidStatus
from websockets.sync.client import connect


def seat(cmd):
    return connect('wss://tamanest-link.tamanest.workers.dev/plus-color',
                   additional_headers={'X-TamaNest': cmd}, open_timeout=12,
                   close_timeout=2, ping_interval=None, max_size=128)


def reject(cmd):
    try:
        with seat(cmd):
            raise AssertionError('unexpected admission')
    except InvalidStatus as error:
        assert error.response.status_code == 404


def record(mode, op, tick, name, kind):
    data = bytearray(20)
    data[0] = 0xad if mode in 'HY' else 0x8d
    data[1] = op
    data[5:10] = name
    data[11] = kind
    data[19] = sum(data) & 255
    return f'F{tick*500000:08x}'+data.hex()


pairs = ('CC', 'CT', 'TC', 'HH', 'XC', 'CX', 'HX', 'XH', 'TX', 'XT', 'HY', 'YH')
for index, modes in enumerate(pairs):
    # Stay within the existing per-IP request limit including negative probes.
    if index in (4, 8):
        time.sleep(62)
    with seat('H'+modes[0]) as host:
        code = host.recv(5)
        assert re.fullmatch('C[0-9]{6}', code)
        reject('J'+dict(C='H', T='T', H='C', X='X', Y='C')[modes[0]]+code[1:])
        with seat('J'+modes[1]+code[1:]) as guest:
            assert host.recv(5) == guest.recv(5) == 'R'
            if modes == 'CC':
                reject('JC'+code[1:])
            swap = modes[0] in 'XY' or modes in ('TC', 'HH')
            tx, rx = (guest, host) if swap else (host, guest)
            src, dst = modes[::-1] if swap else modes
            (rx if dst in 'XY' else tx).send('B')
            assert tx.recv(5) == 'S' and rx.recv(5) == 'W'
            tail = 4 if modes[0] in 'TH' else 2
            for i, op in enumerate([0, 'Y', 0, 1, tail, tail+1], 1):
                frame = expected = 'Y'
                if op != 'Y':
                    name = [224, 249, 108, 28, 255] if src in 'XY' else [1, 2, 3, 4, 5]
                    kind = 42 if op == 1 else 2
                    frame = record(src, op, i, name, kind)
                    if src in 'XY' and dst in 'HT':
                        name = [1, 26, 108, 28, 108]
                        if dst == 'T' and op == 1:
                            kind = 0
                    expected = record(dst, op, i, name, kind)
                tx.send(frame)
                assert rx.recv(5) == expected
                tx, rx = rx, tx
                src, dst = dst, src
            tx.send('A')
            rx.send('A')
            assert tx.recv(5) == rx.recv(5) == 'K'
        print('PASS', modes, 'retry, four records, both acknowledgements')
with seat('HC') as host:
    code = host.recv(5)
    with seat('JC'+code[1:]) as guest:
        assert host.recv(5) == guest.recv(5) == 'R'
        guest.send('X')
        assert host.recv(5) == guest.recv(5) == 'X'
    reject('JC'+code[1:])
print('PASS cancellation and stale code')
