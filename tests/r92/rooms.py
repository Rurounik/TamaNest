# SPDX-License-Identifier: GPL-3.0-or-later
"""Only rooms created by this test. No cartridge data, device IDs or PINs in the log."""
import re
from contextlib import ExitStack
from websockets.sync.client import connect
from websockets.exceptions import InvalidStatus


def join(cmd):
    return connect('wss://tamanest-link.tamanest.workers.dev/ps',
                   additional_headers={'X-TamaNest': cmd}, open_timeout=15,
                   close_timeout=2, ping_interval=None, max_size=2048)


def test(n, cancel=False):
    with ExitStack() as stack:
        peers = [stack.enter_context(join('PH'+str(n)))]
        host = peers[0]
        code = host.recv(10)
        assert re.fullmatch('C[0-9]{6}', code)
        cmd = 'PJW'+code[1:]
        for joined in range(1, n+1):
            if joined > 1:
                peers.append(stack.enter_context(join(cmd)))
            for seat, p in enumerate(peers):
                assert p.recv(10) == f'L{seat}{joined}{n}'
        try:
            with join(cmd):
                raise AssertionError('Over capacity')
        except InvalidStatus as error:
            assert error.response.status_code == 404
        host.send('B')
        for i, peer in enumerate(peers):
            assert peer.recv(10) == f'S{i}{n}'
        if cancel:
            peers[-1].close()
            assert all(p.recv(10) == 'X' for p in peers[:-1])
            print('PASS disconnect before commit')
            return
        for i in reversed(range(1, n)):
            buf = bytes([68, i, 0, 1, i])+bytes(6)
            peers[i].send(buf)
            assert host.recv(10) == buf
        invite = bytes([73, 0, 0, 1, 1])+bytes(35)
        host.send(invite)
        assert all(p.recv(10) == invite for p in peers[1:])
        for seq in range(0, 26, 4):
            frames = {bytes([85, i, seq, int(seq == 24)]) + bytes([i])*(476*min(4, 26-seq))
                      for i in range(1, n)}
            for buf in frames:
                peers[buf[1]].send(buf)
            assert {host.recv(10) for _ in frames} == frames
        for seq in range(0, 63, 4):
            buf = bytes([86, 0, seq, int(seq == 60)])+bytes(476*min(4, 63-seq))
            host.send(buf)
            assert all(p.recv(10) == buf for p in peers[1:])
        for i in range(1, n):
            buf = bytes([90, i, 0, 1, 0, 1])+bytes(7)+bytes([n-1, i])+bytes(6)
            host.send(buf)
            assert peers[i].recv(10) == buf
        for p in peers:
            p.send('A')
        assert all(p.recv(10) == 'K' for p in peers)
        print('PASS', n, 'seats, full-size batches, overflow rejection, unanimous commit')


for count in (2, 3, 4):
    test(count)
test(4, True)
