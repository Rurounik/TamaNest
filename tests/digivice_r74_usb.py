# SPDX-License-Identifier: GPL-3.0-or-later
"""Run the passive USB reader on a mock port. No hardware or pySerial."""
from pathlib import Path
from unittest.mock import patch

reader = {"__name__": "usb", "__file__": str(Path(__file__).with_name("DARK_USB.cmd"))}
source = Path(reader["__file__"]).read_text().split("\n", 1)[1]
exec(compile(source, reader["__file__"], "exec"), reader)
accept = reader["filter_line"]
assert accept(b"[DIGIVICE] R74 blocks age 320000 us count 8")
assert accept(b"[DIGIVICE] R74 blocks 0 us 1000123 999998 1000000 900000 0 0")
assert not accept(b"[DIGIVICE] R74 blocks 0 us 123 123 123 123 123 name")
assert not accept(b"[DIGIVICE] R74 blocks 0 us 1 2 3 4")
assert accept(b"[DIGIVICE] R75 model DIGIVICE 25TH, LCD154")
assert accept(b"[DIGIVICE] R75 model D-3 PAILDRAMON, AMOLED216")
assert accept(b"[DIGIVICE] R76 model DIGIVICE 25TH, LCD154")
assert accept(b"[DIGIVICE] R76 model D-3 PAILDRAMON, AMOLED216")
assert accept(b"[DIGIVICE] R77 model DIGIVICE 25TH, LCD154")
assert accept(b"[DIGIVICE] R77 model D-3 PAILDRAMON, AMOLED216")
assert accept(b"[DIGIVICE] R77 SD ahead 98 pages peak 4100 us")
assert accept(b"[DIGIVICE] R78 ESP-NOW service 68 start free 43800 largest 16384")
assert accept(b"[DIGIVICE] R78 ESP-NOW service 68 stage wifi_init result 257")
assert accept(b"[DIGIVICE] R78 ESP-NOW service 68 paired 1")
assert accept(b"[DIGIVICE] R78 ESP-NOW service 160 TX 35 RX 37 retries 2 rejected 0")
assert not accept(b"[DIGIVICE] R78 ESP-NOW service 68 paired 1 extra")
rows = []
reader["evolution_summary"]([10,14], (14, 4, dict(enumerate([1000000]*4))), rows.append)
assert "20.000 FPS, 2/2" in rows[-1]
reader["evolution_summary"]([10,14], (14, 4, {0:1000000}), rows.append)
assert "incompleta" in rows[-1]


class Port:
    def __init__(self, version):
        self.version = version

    in_waiting = 256
    def read(self, n):
        return (b"[DIGIVICE] R74 blocks age 1000000 us count 3\r\n"
                b"[DIGIVICE] R74 blocks 0 us 1000000 1200000 1000000 0 0 0\r\n").replace(b"R74", self.version)


def key(markers, save):
    if markers:
        return True
    markers.extend([2, 5])
    return False


monitor = reader["monitor"]
for version in (b"R74", b"R75", b"R76", b"R77", b"R78"):
    rows.clear()
    with patch.dict(monitor.__globals__, {"key_stop":key}), patch("time.monotonic", return_value=6.0):
        monitor(Port(version), rows.append)
    assert "16.667 FPS, 0/1" in rows[-1]
print("Digivice USB block alignment and filtering passed for R74, R75, R76, R77 and R78")
