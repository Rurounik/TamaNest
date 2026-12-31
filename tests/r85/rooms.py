# SPDX-License-Identifier: GPL-3.0-or-later
"""Live negative paths. Only use rooms created in this process."""
import re
import time
from websockets.exceptions import InvalidStatus
from websockets.sync.client import connect


def seat(cmd):
    return connect('wss://tamanest-link.tamanest.workers.dev/battle',
                   additional_headers={'X-TamaNest': cmd}, open_timeout=12,
                   close_timeout=2, ping_interval=None, max_size=128)


def expect_reject(cmd):
    try:
        with seat(cmd):
            raise AssertionError('unexpected admission')
    except InvalidStatus as error:
        assert error.response.status_code == 404


with seat('HD') as host:
    code = host.recv(5)
    assert re.fullmatch('C[0-9]{6}', code)
    expect_reject('JP'+code[1:])
    time.sleep(20)  # a human pause, no ping traffic
    with seat('JD'+code[1:]) as guest:
        assert host.recv(5) == guest.recv(5) == 'R'
        expect_reject('JD'+code[1:])
        guest.send('X')
        assert host.recv(5) == guest.recv(5) == 'X'
    expect_reject('JD'+code[1:])
print('Wrong mode, 20s idle, third player, cancellation and stale code passed')

with seat('HP') as host:
    code = host.recv(5)
    assert re.fullmatch('C[0-9]{6}', code)
    with seat('JP'+code[1:]) as guest:
        assert host.recv(5) == guest.recv(5) == 'R'
        host.send('B')
        guest.send('B')
        assert {host.recv(5), guest.recv(5)} == {'S','W'}
    assert host.recv(5) == 'X'
print('Simultaneous starts and disconnect inside battle passed')


# Test the production room with synthetic contacts only. Never log room codes.
def contact(mode, turn):
    import struct
    signature, base = {'J': (0x4470, 0x14), 'W': (0x5758, 0x20)}[mode]
    words = [0x4744, signature, base + turn, 1, 2, 3, 4]
    return 'F' + struct.pack('<8H', *words, sum(words) & 65535).hex()


for mode in ('J', 'W'):
    with seat('H' + mode) as host:
        number = host.recv(5)[1:]
        expect_reject(('JP' if mode == 'J' else 'JD') + number)
        with seat('J' + mode + number) as guest:
            assert host.recv(5) == guest.recv(5) == 'R'
            guest.send('B')
            if mode == 'J':
                guest.send('B')
                try:
                    guest.recv(0.4)
                except TimeoutError:
                    pass
                else:
                    raise AssertionError('must wait for both confirmations')
                host.send('B')
            assert guest.recv(5) == 'S' and host.recv(5) == 'W'
            for turn in range(2 if mode == 'J' else 4):
                sender, receiver = (host, guest) if turn % 2 else (guest, host)
                record = contact(mode, turn)
                sender.send(record)
                assert receiver.recv(5) == record
            guest.send('A')
            assert guest.recv(5) == host.recv(5) == 'K'
    print('PASS', mode, 'native contact count and peer confirmation')
