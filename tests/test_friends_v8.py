"""Build the production Friends core and exercise it with synthetic, private-file-free data."""
from pathlib import Path
import re
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
CORE = ROOT / "main" / "our_classics" / "classic_6502"


class FriendsTests(unittest.TestCase):
    def test_native_profile_and_recovery(self):
        cmake = (CORE.parent / "sources.cmake").read_text()
        flags = re.search(r'COMPILE_DEFINITIONS "(T7_FASTRUN;[^"]+)"', cmake).group(1)
        files = [*sorted(CORE.glob("vintage_t7*.c")), CORE / "vintage_tn_t7_port.c",
                 CORE / "vintage_figure_data.c"]
        with tempfile.TemporaryDirectory() as td:
            exe = Path(td) / "friends"
            subprocess.run(["gcc", "-std=gnu11", "-O2", "-I", CORE,
                            *["-D" + f for f in flags.split(";")],
                            ROOT / "tests" / "friends_v8.c", *files, "-lm", "-o", exe], check=True)
            subprocess.run([exe], cwd=td, check=True)
