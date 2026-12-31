# SPDX-License-Identifier: GPL-3.0-or-later
"""Own rooms and synthetic records only. No firmware or save data."""
import re
import time
from websockets.sync.client import connect


def seat(cmd):
    return connect('wss://tamanest-link.tamanest.workers.dev/4u',
                   additional_headers={'X-TamaNest': 'V'+cmd},
                   open_timeout=12, close_timeout=2, compression=None,
                   ping_interval=None, max_size=2048)


def exchange(x, y, number, sizes):
    assert x.recv(5) == 'S' and y.recv(5) == 'W'
    before = time.monotonic()
    data_op = [0, 0, 160, 32, 34, 36, 40, 38][number]
    ops = [data_op, data_op+1]
    if number != 2:
        ops = [0, 1]+ops+[144, 145]
        sizes = [262]*2+sizes+[262]*2
    for length, op in zip(sizes, ops, strict=True):
        payload = bytearray(length)
        payload[:4] = payload[76:80] = (length-4).to_bytes(4, 'little')
        payload[4:10] = b'TAMAGO'
        payload[80], payload[98] = number, op
        for j in range(0, length, 2048):
            x.send(bytes(payload[j:j+2048]))
        for j in range(0, length, 2048):
            assert y.recv(8) == payload[j:j+2048]
        x, y = y, x
    x.send('A')
    y.send('A')
    result = x.recv(8), y.recv(8)
    print('PASS activity', number, len(ops), 'records', sum(sizes), 'bytes',
          round((time.monotonic()-before)*1000), 'ms')
    return result


if __name__ == "__main__":
    for number, (pair, sizes) in enumerate([
        ('gr', [364, 364]), ('rd', [262, 7306]), ('sl', [3982, 11026]),
        ('rx', [5474, 11026]), ('am', [7306, 7430]), ('rp', [20322, 11026])
    ], 2):
        with seat('H'+pair[0]) as host:
            code = host.recv(5)
            assert re.fullmatch('C[0-9]{6}', code)
            with seat('J'+pair[1]+code[1:]) as guest:
                assert host.recv(5) == guest.recv(5) == 'R'+pair
                x, y = (host, guest) if pair[0] in 'gdsxap' else (guest, host)
                y.send('B')
                x.send('B')
                result = exchange(x, y, number, sizes)
                if number != 3:
                    assert result == ('K', 'K')
                    continue
                assert all(re.fullmatch('K[0-9a-f]{32}', k) for k in result)
                assert result[0] != result[1]
        # Both sockets were released. Use the original code, listener first.
        # No second room, no second pair of start messages.
        time.sleep(2)
        with seat('Zl'+code[1:]+result[1][1:]) as listener:
            time.sleep(1)
            with seat('Zs'+code[1:]+result[0][1:]) as sender:
                assert exchange(sender, listener, 4, [3982, 11026]) == ('K', 'K')
        print('PASS Dress Up return, same room, no second confirmation')
