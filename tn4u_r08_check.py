"""USB monitor for the AMOLED build. Keeps TN4U_CHECK_R08.cmd and its options.
Captures the serial stream on the computer only. Does not send a command,
toggle the boot pins, open a game file or use an update transaction.
"""
import argparse
from datetime import datetime
import json
from pathlib import Path
import re
import sys
import time

ROOT = Path(__file__).resolve().parent
USB_ID = (0x303A, 0x1001)
COM = re.compile(r'COM[1-9][0-9]*', re.I)


def audit(root):
    stamp = root / 'build-amoled216' / 'validated_app.json'
    try:
        app = json.loads(stamp.read_text(encoding='utf-8'))
        if isinstance(app, dict):
            return f"Build no PC: {app.get('project','?')} {app.get('version','?')}"
    except (OSError, ValueError):
        pass
    return 'Sem dados do build local. A captura USB continua disponivel.'


def ports_for(ports, requested=None):
    available = {p.device.upper() for p in ports if COM.fullmatch(p.device)
                 and (p.vid, p.pid) == USB_ID}
    if requested:
        available.intersection_update({requested.upper()})
    return sorted(available)


def connect(serial, port):
    # Set the two lines before opening. Never reset the running game.
    dev = serial.Serial(port=None, baudrate=115200, timeout=.20,
                        rtscts=False, dsrdtr=False, xonxoff=False)
    dev.dtr = False
    dev.rts = False
    dev.port = port
    try:
        dev.open()
    except BaseException:
        dev.close()
        raise
    return dev


def stopped():
    if sys.platform == 'win32':
        import msvcrt
        return msvcrt.kbhit() and msvcrt.getwch() in ('\r', '\x1b')
    return False


def monitor(serial, list_ports, log, status, requested=None, stop=stopped, sleep=time.sleep):
    dev = last = None
    try:
        while not stop():
            if dev is None:
                try:
                    ports = ports_for(list_ports.comports(), requested)
                    if len(ports) != 1:
                        msg = ('Conecte o AMOLED por USB de dados. Saia do modo USB DRIVE.'
                               if not ports else f'Escolha uma placa com --port COMx. Detectadas: {ports}')
                        if msg != last:
                            status(msg)
                            last = msg
                        sleep(.5)
                        continue
                    dev = connect(serial, ports[0])
                except (serial.SerialException, OSError) as exc:
                    msg = f'Feche o monitor ou o atualizador que esteja usando a porta. {exc}'
                    if last != msg:
                        status(msg)
                        last = msg
                    sleep(.5)
                    continue
                status(f'{ports[0]} a 115200. Abra o jogo. Enter encerra a captura.')
                last = None
                connected = time.monotonic()
                received = False
            try:
                data = dev.read(min(dev.in_waiting or 1, 4096))
            except (serial.SerialException, OSError):
                dev.close()
                dev = None
                status('USB desconectado. Aguardando reconexao.')
                sleep(.5)
                continue
            if data:
                received = True
                log.write(data)
                log.flush()
                sys.stdout.write(data.decode('utf-8', 'replace'))
                sys.stdout.flush()
            elif not received and time.monotonic() - connected > 8:
                status('Sem dados ainda. Mantenha a tela do PIX acesa. A PIX6 envia [PIX] durante o jogo.')
                received = True
    except KeyboardInterrupt:
        pass
    finally:
        if dev is not None:
            dev.close()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--port')
    parser.add_argument('--check-only', action='store_true', help='Verificar o build local sem abrir a porta')
    args = parser.parse_args()
    if args.port and not COM.fullmatch(args.port):
        parser.error('Use --port COM5, por exemplo.')
    print(audit(ROOT), flush=True)
    if args.check_only:
        return 0
    try:
        import serial
        from serial.tools import list_ports
        if not hasattr(serial, 'Serial'):
            raise ImportError
    except ImportError:
        print('PySerial ausente. Use o Python do ESP-IDF ou rode python -m pip install pyserial.')
        return 1
    name = 'PIX6_USB_' + datetime.now().strftime('%Y%m%d-%H%M%S-%f') + '.log'
    path = ROOT / name
    try:
        with path.open('xb') as log:
            def status(message):
                line = f'\n[PC {datetime.now().isoformat(timespec="seconds")}] {message}\n'
                log.write(line.encode('utf-8'))
                log.flush()
                print(line, end='', flush=True)
            status(audit(ROOT))
            status('Arquivo no computador: ' + name)
            monitor(serial, list_ports, log, status, args.port)
            status('Captura encerrada.')
    except OSError as exc:
        print('Falha no arquivo do PC:', exc)
        return 1
    print('Log no PC:', path)
    return 0


if __name__ == '__main__':
    sys.exit(main())
