"""Single-session USB OTA updater. Reuses the original transaction and lock."""
import argparse
import sys
import traceback
from update_auto_amoled import ROOT, Tee, acquire_lock, auto_port, require, update

class Device:
    def __init__(self, port, api=None):
        self.port = port
        self.api = api
        self.esp = None
        self.owner = None
        self.reset_done = False

    def __enter__(self):
        return self

    def __exit__(self, exc_type, exc_value, tb):
        # The original ROM loader and the stub share the same serial handle.
        # Close even if stub loading, transfer, or verification failed.
        if self.owner is not None:
            try:
                self.owner.__exit__(exc_type, exc_value, tb)
            finally:
                self.owner = self.esp = None

    def identity(self):
        require(not self.reset_done, "Device already reset")
        require(auto_port() == self.port, "USB port changed")

    def capacity(self):
        require(self.esp is None, "Duplicate flash connection")
        if self.api is None:
            from esptool import cmds
            self.api = cmds
        api = self.api
        # Ensure this API is available before opening or writing to flash.
        for name in ('connect_esp', 'run_stub', 'attach_flash', 'detect_flash_size',
                     'read_flash', 'write_flash', 'verify_flash', 'reset_chip'):
            require(callable(getattr(api, name, None)), f"Unsupported esptool API: {name}. Use original updater.")
        self.owner = api.connect_esp(port=self.port, chip='esp32s3', initial_baud=115200)
        require(self.owner.CHIP_NAME == 'ESP32-S3', 'Expected ESP32-S3')
        self.esp = api.run_stub(self.owner)
        require(self.esp.IS_STUB, 'Flash stub unavailable. Use original updater.')
        api.attach_flash(self.esp)
        size = api.detect_flash_size(self.esp)
        require(str(size).upper().replace(' ', '') == '16MB', f'Expected 16 MB flash, got {size}')
        self.esp.change_baud(2000000)
        print('USB session ready: 16 MB, 2000000 baud; one stub for all steps.', flush=True)

    def read(self, addr, size, path):
        data = self.api.read_flash(self.esp, addr, size, no_progress=True)
        require(isinstance(data, (bytes, bytearray)) and len(data) == size, 'Incomplete flash read')
        path.write_bytes(data)
        return bytes(data)

    def write(self, addr, path):
        # Never erase all; preserve firmware header; retain esptool safety checks.
        self.api.write_flash(self.esp, [(addr, path.read_bytes())],
                             flash_size='keep', flash_mode='keep', flash_freq='keep',
                             compress=True, erase_all=False, force=False)

    def verify(self, addr, path):
        self.api.verify_flash(self.esp, [(addr, path.read_bytes())],
                              flash_size='keep', flash_mode='keep', flash_freq='keep')

    def cmd(self, *args, after='no-reset', baud='460800'):
        # The original transaction uses cmd only for the final reset (including --check).
        require(args == ('flash-id',) and after == 'hard-reset', 'Unsupported fast command')
        require(not self.reset_done, 'Duplicate reset')
        self.api.reset_chip(self.esp, 'hard-reset')
        self.reset_done = True
        return ''

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check', action='store_true', help='Read-only OTA preflight')
    args = parser.parse_args()
    try:
        lock = acquire_lock(ROOT)
    except (Exception, KeyboardInterrupt) as exc:
        print('STOP (before USB access):', exc, flush=True)
        return 1
    original, olderr = sys.stdout, sys.stderr
    try:
        try:
            log = (ROOT / 'UPDATE_AUTO.log').open('w', encoding='utf-8')
        except OSError as exc:
            print('STOP (opening log):', exc, flush=True)
            return 1
        with log:
            sys.stdout = sys.stderr = Tee(original, log)
            try:
                print('TamaNest AMOLED 2.16 | FAST USB OTA | one session | 2000000 baud')
                with Device(auto_port()) as dev:
                    update(dev, args.check)
                return 0
            except (Exception, KeyboardInterrupt) as exc:
                print(f'STOP: {type(exc).__name__}: {exc}')
                traceback.print_exc()
                print('Check UPDATE_AUTO.log and update_transactions transaction state.')
                print('No automatic retry or fallback; no full erase/repartition requested.')
                return 1
            finally:
                sys.stdout, sys.stderr = original, olderr
    finally:
        if lock is not None:
            lock.close()

if __name__ == '__main__':
    sys.exit(main())
