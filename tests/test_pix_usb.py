"""Exercise the command's actual receiver with a virtual Windows COM port."""
import io
from pathlib import Path
import sys
import tempfile
import unittest
from contextlib import redirect_stdout
from types import SimpleNamespace
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
import tn4u_r08_check as monitor


class PixUsb(unittest.TestCase):
    def test_optional_metadata(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            self.assertIn('continua disponivel', monitor.audit(root))
            build = root / 'build-amoled216'
            build.mkdir()
            path = build / 'validated_app.json'
            path.write_text('{"version":"pix2"}')
            self.assertIn('pix2', monitor.audit(root))
            path.write_text('incomplete')
            self.assertIn('continua disponivel', monitor.audit(root))
            with patch.object(sys, 'argv', ['tn4u_r08_check.py', '--check-only']), \
                    patch.object(monitor, 'ROOT', root), redirect_stdout(io.StringIO()):
                self.assertEqual(monitor.main(), 0)
            self.assertEqual(list(root.glob('*.log')), [])

    def test_receive_only_with_reconnection(self):
        port = lambda name: SimpleNamespace(vid=0x303A, pid=0x1001, device=name)
        decoy = SimpleNamespace(vid=0x1234, pid=0x9999, device='COM3')
        self.assertEqual(monitor.ports_for([port('COM2'), decoy], 'COM3'), [])
        self.assertEqual(monitor.ports_for([port('COM2'), port('COM7')], 'com7'), ['COM7'])
        scans = iter([[], [port('COM2'), port('COM4')], [port('COM2')], [port('COM5')]])
        lines = [b'[PIX] #1 speed=100%\r\n', b'[PI', b'X] #2 empty=0 gaps=0\r\n']
        devices, info, active = [], [], []
        log = io.BytesIO()

        class Serial:
            in_waiting = 64
            def __init__(self, **kwargs):
                self.options = kwargs
                self.incoming = [lines[0]] if not devices else list(lines[1:])
                self.closed = False
                devices.append(self)
            def open(self):
                active.append((self.port, self.dtr, self.rts))
            def close(self):
                self.closed = True
            def read(self, count):
                if not self.incoming:
                    raise OSError('disconnected')
                return self.incoming.pop(0)
            def write(self, *_):
                raise AssertionError('the monitor must never transmit')

        with redirect_stdout(io.StringIO()):
            monitor.monitor(SimpleNamespace(Serial=Serial, SerialException=OSError),
                            SimpleNamespace(comports=lambda: next(scans)), log, info.append,
                            stop=lambda: len(devices) == 2 and not devices[1].incoming,
                            sleep=lambda _: None)
        self.assertEqual(active, [('COM2', False, False), ('COM5', False, False)])
        self.assertTrue(all(dev.closed and dev.options['baudrate'] == 115200 for dev in devices))
        self.assertEqual(log.getvalue(), b''.join(lines))
        self.assertTrue(any('reconexao' in msg for msg in info))

    def test_launcher_targets_current_monitor(self):
        command = (ROOT / 'TN4U_CHECK_R08.cmd').read_text()
        self.assertIn('tn4u_r08_check.py', command)
        self.assertNotIn('flash', command.lower())
        self.assertIn('TAMANEST_TOOLS', command)
        self.assertIn('PIX5_USB_', (ROOT / 'tn4u_r08_check.py').read_text())
        for name in ('pix_session.inc', 'pix_diag.h'):
            contents = (ROOT / 'main' / name).read_text()
            self.assertNotIn('SAVE PIX LOG', contents)
            self.assertNotIn('.log"', contents.lower())
        self.assertNotIn('fopen(', (ROOT / 'main' / 'pix_diag.h').read_text())
