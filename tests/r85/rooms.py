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
