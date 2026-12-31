# SPDX-License-Identifier: GPL-3.0-or-later
"""Room number first. Only synthetic records, no ROMs or save data."""
import re
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1]/"r96"))
from rooms import seat, exchange

for pair, roles, activity, sizes in [
    ("xr", "xr", 5, [5474, 11026]), ("rx", "rx", 5, [5474, 11026]),
    ("xx", "xr", 5, [5474, 11026]), ("gr", "gr", 2, [364, 364]),
    ("gg", "gr", 2, [364, 364]), ("dd", "dr", 3, [262, 7306]),
    ("pp", "pr", 7, [20322, 11026]), ("am", "am", 6, [7306, 7430]),
    ("px", "M", 0, [])
]:
    with seat("Hn") as host:
        code=host.recv(10)
        assert re.fullmatch("C[0-9]{6}",code)
        with seat("Jn"+code[1:]) as guest:
            assert host.recv(10)==guest.recv(10)=="P"
            host.send("P"+pair[0])
            guest.send("P"+pair[1])
            if not activity:
                assert host.recv(10)==guest.recv(10)==roles
                print("PASS different activities after joining")
                continue
            assert host.recv(10)==guest.recv(10)=="R"+roles
            x,y=(host,guest) if roles[0] in "gdxpa" else (guest,host)
            x.send("B")
            y.send("B")
            a,b=exchange(x,y,activity,sizes)
            if activity==3:
                assert a!=b and all(re.fullmatch("K[0-9a-f]{32}",s) for s in (a,b))
            else:
                assert a==b=="K"
                print("PASS 4U public room",pair)
    if activity==3:
        with seat("Zs"+code[1:]+a[1:]) as sender, seat("Zl"+code[1:]+b[1:]) as listener:
            assert exchange(sender,listener,4,[3982,11026])==("K","K")
            print("PASS 4U same Dress Up room")
