"""Production accelerometer and sound tests. No cartridge or ESP-IDF required."""
import hashlib
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


class PendulumFeedback(unittest.TestCase):
    def test_strokes_and_mixer(self):
        with tempfile.TemporaryDirectory() as temp:
            exe = Path(temp) / 'pendulum'
            subprocess.run(['gcc', '-std=c11', '-Wall', '-Wextra', '-Werror', '-O2',
                            '-I', ROOT/'main', '-I', ROOT/'components/dmc',
                            ROOT/'tests/penc_feedback_test.c', '-lm', '-o', exe], check=True)
            subprocess.run([exe], cwd=temp, check=True, timeout=10)
            # Compare signed little-endian PCM, independent of WAV headers.
            pcm = subprocess.check_output([exe, '--preview'], cwd=temp, timeout=10)
            self.assertEqual(len(pcm), 5 * 32000 * 2)
            self.assertEqual(hashlib.sha256(pcm[200*64:520*64]).hexdigest(),
                             'ad81b5df50ee86a866c6e146fbd6e48d14a1d4d378874304463e7747ca03892c')
            self.assertEqual(hashlib.sha256(pcm).hexdigest(),
                             '6a40247574147ee7cb7bae68010fcbdc31ca1b9f6cdb528f827e1f84d9aacc8a')


if __name__ == '__main__':
    unittest.main()
