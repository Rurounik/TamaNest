# SPDX-License-Identifier: GPL-3.0-or-later
"""Two real WSS clients. Synthetic traffic only."""
import re
from websockets.sync.client import connect


def seat(cmd):
    return connect("wss://tamanest-link.tamanest.workers.dev/mix",
                   additional_headers={"X-TamaNest": cmd},
                   open_timeout=12, close_timeout=2, compression=None,
                   ping_interval=None, max_size=4096)


for a,b in ("pp","ff","mm","gr","rg","sr","rs","Lp","pL","Dg","gD","mg"):
    with seat("HK") as home:
        code = home.recv(8)
        assert re.fullmatch(r"C[0-9]{6}", code)
        with seat("JK"+code[1:]) as other:
            assert home.recv(8) == other.recv(8) == "R"
            other.send("B"+b)
            home.send("B"+a)
            if a+b == "mg":
                assert home.recv(8) == other.recv(8) == "M"
                print("PASS activity mismatch")
                continue
            x,y = (other,home) if b in "sLD" else (home,other)
            assert x.recv(8) == "S" and y.recv(8) == "W"
            for i in range(8):
                for u,v,addr in ((x,y,5),(y,x,4)):
                    record = bytes([0,192,addr,16,0,0,193])
                    u.send(record)
                    assert v.recv(8) == record
            burst = bytes([1,192,5,16])+bytes(4091)+bytes([193])
            for _ in range(30 if a+b == "pp" else 1):
                x.send(burst)
                assert y.recv(8) == burst
            for u,v,data in ((x,y,[2,192,5,83,225,17,193]),(y,x,[3,192,4,115,9,9,193])):
                u.send(bytes(data))
                assert v.recv(8) == bytes(data)
            y.send("A")
            x.send("A")
            assert x.recv(8) == y.recv(8) == "K"
            print("PASS M!X",a+b)
