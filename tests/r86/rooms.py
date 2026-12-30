# SPDX-License-Identifier: GPL-3.0-or-later
"""Small production smoke test using only synthetic game packets and our own seats."""
import re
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


for modes in ('CC', 'CT', 'TC', 'HH', 'XC', 'CX'):
    with seat('H'+modes[0]) as host:
        code = host.recv(5)
        assert re.fullmatch('C[0-9]{6}', code)
        reject('J'+dict(C='H', T='T', H='C', X='T')[modes[0]]+code[1:])
        with seat('J'+modes[1]+code[1:]) as guest:
            assert host.recv(5) == guest.recv(5) == 'R'
            if modes == 'CC':
                reject('JC'+code[1:])
            tx, rx = (guest, host) if modes[0] in 'THX' else (host, guest)
            (rx if 'X' in modes else tx).send('B')
            assert tx.recv(5) == 'S' and rx.recv(5) == 'W'
            prefix = 0xad if modes == 'HH' else 0x8d
            tail = 4 if modes[0] in 'TH' else 2
            for i, op in enumerate([0, 'Y', 0, 1, tail, tail+1], 1):
                frame = 'Y'
                if op != 'Y':
                    data = bytes([prefix, op])+bytes(17)+bytes([prefix+op])
                    frame = f'F{i*500000:08x}'+data.hex()
                tx.send(frame)
                assert rx.recv(5) == frame
                tx, rx = rx, tx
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
