"""Host checks for the production PIX core, controls, saves and audio queue.
Optional replay with legal dumps: PIX_ROMS=... python3 tests/test_pix.py
"""
import hashlib
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
PIX = ROOT / 'components/pix'


class Pix(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(cls.tmp.cleanup)
        cls.exe = Path(cls.tmp.name) / 'pix-test'
        units = sorted((PIX/'core').glob('pix_*.c'))
        subprocess.run(['gcc', '-std=gnu17', '-Os', '-Wall', '-Wextra', '-Werror',
                        '-Wno-unused-variable', '-Wno-unused-function', '-Wno-sign-compare',
                        '-Wno-unused-but-set-variable', '-Wno-misleading-indentation',
                        '-fno-strict-aliasing', '-fwrapv', '-DPIX_STATE_PTR', '-DPIX_PAL_PTR',
                        '-DPX_CACHE_PAGES=315', '-I', PIX, '-I', PIX/'core', '-I', ROOT/'main',
                        *units, PIX/'pix_cart.c', ROOT/'tests/pix_host.c', '-lm', '-o', cls.exe],
                       check=True)

    def test_inputs_audio_and_bad_media(self):
        subprocess.run([self.exe], cwd=self.tmp.name, check=True, timeout=20)

    def test_timer_bridge(self):
        subprocess.run([self.exe, 'pcm'], cwd=self.tmp.name, check=True, timeout=20)

    @unittest.skipUnless(os.getenv('PIX_ROMS'), 'Supply PIX_ROMS to replay both SPI dumps')
    def test_games(self):
        for name in ('spi_v3.BIN', 'spi_party.BIN'):
            with self.subTest(name=name):
                rom = (Path(os.environ['PIX_ROMS']) / name).resolve(strict=True)
                before = hashlib.sha256(rom.read_bytes()).digest()
                subprocess.run([self.exe, rom, 'party' if 'party' in name else 'wave2'],
                               cwd=self.tmp.name, check=True, timeout=120)
                self.assertEqual(hashlib.sha256(rom.read_bytes()).digest(), before)


if __name__ == '__main__':
    unittest.main(verbosity=2)
