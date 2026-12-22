"""Compensated light sleep, active events, input and board cleanup."""
from pathlib import Path
import subprocess
import tempfile
import unittest


class NestMinute(unittest.TestCase):
    def test_mix_sleep(self):
        here = Path(__file__).resolve().parent
        with tempfile.TemporaryDirectory() as folder:
            exe = Path(folder) / 'mix_sleep'
            subprocess.run(['gcc', '-std=gnu11', '-Wall', '-Wextra', '-Werror',
                            '-Wno-unused-function', '-DTC_HOST', '-O2',
                            '-I', here.parent / 'main',
                            '-I', here.parent / 'components/tama_core',
                            here / 'mix_sleep_test.c', '-o', exe], check=True)
            subprocess.run([exe], check=True, timeout=10)

    def test_light_sleep(self):
        here = Path(__file__).resolve().parent
        with tempfile.TemporaryDirectory() as folder:
            exe = Path(folder) / 'light_sleep'
            subprocess.run(['gcc', '-std=c11', '-Wall', '-Wextra', '-Werror',
                            '-O2', '-I', here.parent / 'main',
                            here / 'nest_minute_test.c', '-o', exe], check=True)
            subprocess.run([exe], check=True, timeout=10)


if __name__ == '__main__':
    unittest.main()
