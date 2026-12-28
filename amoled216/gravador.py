"""Programador USB para instalacoes existentes do TamaNest AMOLED 2.16 e LCD 1.54."""
import hashlib
import os
import re
import struct
import time
import zlib

# Tabela de particoes do projeto Wavie 1.18.0. Nunca e gravada pelo programador.
TABLE_SHA = 'ca8e2b6d0207f5a82d0b60da5f226bda87d509955b0621a2030454a39d9c92d8'
TABLE_POS = 0x8000
SLOTS = (0x10000, 0x310000)
SLOT_SIZE = 0x300000
OTA_POS = 0x610000
SECTOR = 4096
EMPTY = 0xFFFFFFFF
STANDARD_USB = {
    (0x303A, 0x1001), (0x303A, 0x0002), (0x303A, 0x0003),
    (0x10C4, 0xEA60), (0x10C4, 0xEA70), (0x10C4, 0xEA71),
    (0x1A86, 0x7523), (0x1A86, 0x55D4), (0x1A86, 0x55D3),
    (0x1A86, 0x55D2), (0x0403, 0x6001), (0x0403, 0x6010),
}


class Stop(RuntimeError):
    """A validacao falhou. Nao tentar gravar de novo automaticamente."""


def check_table(table):
    if hashlib.sha256(table).hexdigest() != TABLE_SHA:
        raise Stop('Tabela diferente da Wavie 1.18.0 (dois slots de 3 MiB). '
                   'Esta ferramenta nao migra particoes nem faz instalacao inicial.')


def header(buf, *, project='tamanest'):
    if (len(buf) < 112 or buf[0] != 0xE9 or buf[12:14] != b'\x09\x00'
            or buf[32:36] != b'\x32\x54\xcd\xab'):
        raise Stop('Cabecalho do aplicativo invalido ou chip diferente de ESP32-S3.')
    name = buf[80:112].split(b'\0', 1)[0]
    if name != project.encode('ascii'):
        raise Stop(f'Aplicativo {name!r} incompativel. Esperado {project}.')
    return buf[48:80].split(b'\0', 1)[0].decode('ascii', 'replace')


def check_image(image, *, project='tamanest'):
    version = header(image, project=project)
    if not 0 < len(image) <= SLOT_SIZE:
        raise Stop('Firmware maior que o slot de 3 MiB.')
    if not 1 <= image[1] <= 16 or image[23] != 1:
        raise Stop('Imagem ESP-IDF incompleta ou sem SHA-256.')
    end = 24
    for _ in range(image[1]):
        if end + 8 > len(image):
            raise Stop('Segmento do firmware truncado.')
        size, = struct.unpack_from('<I', image, end + 4)
        end += 8 + size
    # Formato ESP-IDF: segmentos, padding e checksum ate o proximo bloco,
    # depois o digest da imagem. Somente o binario local gerado pelo build.
    end = (end // 16 + 1) * 16
    if end + 32 != len(image) or hashlib.sha256(image[:end]).digest() != image[end:]:
        raise Stop(f'O tamanho ou o SHA-256 interno de {project}.bin e invalido. Recompile.')
    return version


def selected_slot(data):
    """ESP-IDF 6.1, rollback habilitado, sem factory. Nunca escreve otadata."""
    if len(data) != 2 * SECTOR:
        raise Stop('Leitura incompleta de otadata.')
    if data == b'\xff' * len(data):
        return 0
    valid = []
    for offset in (0, SECTOR):
        record = data[offset:offset + 32]
        if record == b'\xff' * 32:
            continue
        seq, state, crc = struct.unpack('<I20xII', record)
        if state in (3, 4):   # INVALID, ABORTED
            continue
        if seq in (0, EMPTY) or crc != zlib.crc32(record[:4], EMPTY):
            raise Stop('Registro de inicializacao OTA inconsistente. Nenhum slot sera escolhido.')
        if state in (0, 1):   # NEW, PENDING_VERIFY
            raise Stop('Atualizacao OTA pendente. Inicie o aparelho e aguarde o menu antes de tentar de novo.')
        if state not in (2, EMPTY):  # VALID, UNDEFINED
            raise Stop('Estado OTA desconhecido.')
        valid.append(seq)
    if not valid:
        raise Stop('Nenhum slot OTA valido. Gravacao cancelada.')
    return (max(valid) - 1) % len(SLOTS)


def _win_names():
    """Apenas nomes do mapa de portas do Windows. Nao abre as portas."""
    names = {}
    if os.name != 'nt':
        return names
    try:
        import winreg
        with winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE, r'HARDWARE\DEVICEMAP\SERIALCOMM') as key:
            for i in range(winreg.QueryInfoKey(key)[1]):
                driver, name, _ = winreg.EnumValue(key, i)
                names[str(name).upper()] = driver
    except (OSError, ImportError):
        pass  # pySerial funciona sem acesso ao registro
    return names


def _info(p, driver=''):
    fields = [str(getattr(p, k, '') or '') for k in
              ('description', 'manufacturer', 'product', 'interface', 'hwid')]
    text = ' '.join(fields + [driver]).upper()
    vid, pid = getattr(p, 'vid', None), getattr(p, 'pid', None)
    # Alguns drivers informam os identificadores somente pelo campo HWID.
    m = re.search(r'VID[:_ ]PID[= ]([0-9A-F]{4}):([0-9A-F]{4})|'
                  r'VID_([0-9A-F]{4})[&+]PID_([0-9A-F]{4})', text)
    if m and (vid is None or pid is None):
        vid, pid = (int(x, 16) for x in m.groups() if x is not None)
    if any(word in text for word in ('BTHENUM', 'BTHMODEM', 'BTHLE', 'BLUETOOTH', 'RFCOMM')):
        kind = 'Bluetooth'
    elif (vid == 0x303A or 'VID_303A' in text or 'ESPRESSIF' in text or
          'TAMANEST' in text or 'WAVESHARE' in text or
          re.search(r'ESP32[ -]?S3|USB JTAG[/ ]SERIAL', text)):
        kind = 'ESP'
    elif ((vid, pid) in STANDARD_USB or
          re.search(r'\b(?:CP210\w*|CH34[0-9A-Z]*|CH910[0-9A-Z]*|CH343\w*|FT232\w*)\b', text)):
        kind = 'USB-UART'
    elif vid is not None or 'USB' in text or 'FTDIBUS' in text:
        kind = 'USB'
    else:
        kind = 'sem ID'
    name = p.device.upper()
    desc = ' '.join(fields[0].split())[:95] or 'Porta serial'
    detail = f' {vid:04X}:{pid:04X}' if isinstance(vid, int) and isinstance(pid, int) else ''
    return kind, f'{name}  {desc}  [{kind}{detail}]'


def _ports(ports):
    drivers = _win_names()
    result = {}
    for p in ports:
        if re.fullmatch(r'COM[0-9]+', p.device, re.I):
            n = p.device.upper()
            result[n] = _info(p, drivers.get(n, ''))
    return dict(sorted(result.items(), key=lambda item: int(item[0][3:])))


def _show(rows):
    print('[USB] Portas do Windows:')
    if not rows:
        print('  Nenhuma COM presente.')
    for kind, desc in rows.values():
        print('  ' + desc + (' - ignorada' if kind == 'Bluetooth' else ''))


def _candidates(rows):
    return [name for name, (kind, _) in rows.items() if kind != 'Bluetooth']


def _known(rows):
    return [name for name, (kind, _) in rows.items() if kind in ('ESP', 'USB-UART')]


def _select(rows, names, ask):
    if not names:
        raise Stop('Nenhuma COM serial disponivel para o Waveshare. Confira o cabo de dados, '
                   'saia de USB DRIVE e conecte o USB segurando BOOT. Solte BOOT e repita o mesmo comando.')
    print('[USB] Selecione somente o Waveshare. Nenhuma porta foi aberta.')
    for i, name in enumerate(names, 1):
        print(f'  {i} - {rows[name][1]}')
    try:
        answer = ask('Digite COMx ou o indice da lista (Enter cancela): ').strip().upper()
    except EOFError:
        answer = ''
    if answer in names:
        return answer
    if answer.isdecimal() and 1 <= int(answer) <= len(names):
        return names[int(answer) - 1]
    if 'COM' + answer in names:
        return 'COM' + answer
    raise Stop('Selecao cancelada. Nenhum flash iniciado.')


def _pick(rows, override, ask):
    names = _candidates(rows)
    if override:
        if override not in names:
            raise Stop(f'Porta {override} indisponivel para USB. Confira TN_PORT e o cabo.')
        return override
    known = _known(rows)
    if len(known) == 1:
        return known[0]
    return _select(rows, known or names, ask)


def choice(ports, override='', ask=input):
    return _pick(_ports(ports), override.strip().upper(), ask)


def _manual_requested():
    if os.name == 'nt':
        try:
            import msvcrt
            return msvcrt.kbhit() and msvcrt.getwch().upper() == 'M'
        except (ImportError, OSError):
            pass
    return False


def find_port(list_ports, ask=input):
    """Descobre a COM por USB ou pela reconexao. Nunca varre as portas enviando dados."""
    override = os.environ.get('TN_PORT', '').strip().upper()
    def scan():
        return _ports(list_ports.comports())

    def report(name):
        print('[USB] Porta selecionada:', name)
        return name

    rows = scan()
    _show(rows)
    if override:
        for _ in range(12):
            if override in rows:
                break
            time.sleep(0.30)
            rows = scan()
        return report(_pick(rows, override, ask))
    if _known(rows):
        return report(_pick(rows, '', ask))

    print('[USB] Ainda sem identificacao automatica. Feche o monitor serial e saia de USB DRIVE.')
    print('  Tire apenas o cabo USB do Waveshare, aguarde 2 segundos e conecte novamente.')
    print('  Se preciso, segure BOOT ao reconectar o USB e solte em seguida.')
    print('  Aguardando por ate 30 s. Pressione M para escolher a COM manualmente.')
    # Use a porta que surgiu depois de conectar o cabo, mesmo que o Windows
    # reutilize o numero anterior ou troque a COM ao entrar em modo BOOT.
    original = set(rows)
    removed = set()
    previous = ()
    stable = 0
    for _ in range(120):
        if _manual_requested():
            rows = scan()
            break
        time.sleep(0.25)
        current = scan()
        if current != rows:
            _show(current)
        rows = current
        removed.update(original.difference(rows))
        fresh = [p for p in _candidates(rows) if p not in original or p in removed]
        eligible = fresh or _known(rows)
        stable = stable + 1 if tuple(eligible) == previous else 1
        previous = tuple(eligible)
        if eligible and stable >= 4:
            if len(eligible) == 1:
                return report(eligible[0])
            return report(_pick({k: rows[k] for k in eligible}, '', ask))
    return report(_select(rows, _candidates(rows), ask))


def speeds():
    value = os.environ.get('TN_BAUD', '').strip()
    if not value:
        return (2000000, 921600, 460800)
    if value not in ('115200', '230400', '460800', '921600', '1000000', '1500000', '2000000'):
        raise Stop('TN_BAUD invalido. Exemplo: set TN_BAUD=921600')
    return (int(value),)


def supports_diff():
    from importlib.metadata import version
    match = re.match(r'^5\.(\d+)', version('esptool'))
    return match is not None and int(match.group(1)) >= 2


def flash_options(previous, image, actual):
    options = {'compress': True}
    if previous is None:
        return options
    if not supports_diff():
        print('[FAST UPDATE] esptool anterior a 5.2. Enviando o aplicativo completo.')
        return options
    # Compare o mesmo comprimento lido na placa. Se o app cresceu, confira
    # tambem que a extensao esta vazia. Nao confie em uma copia de outro pet.
    baseline = previous[:len(image)].ljust(len(image), b'\xff')
    if hashlib.md5(baseline, usedforsecurity=False).hexdigest() != actual:
        print('[FAST UPDATE] A versao anterior difere da placa. Enviando o aplicativo completo.')
        return options
    print('[FAST UPDATE] Base confirmada. Gravacao diferencial por setores.')
    options['diff_with'] = [baseline]
    return options


def program(cmds, port, image, table, bauds, previous=None, *, project='tamanest'):
    # O atalho fixa o projeto esperado. As duas placas usam ESP32-S3 e a mesma tabela.
    version = check_image(image, project=project)
    check_table(table)
    # O MD5 aqui serve para a comparacao de transferencia suportada pelo stub.
    wanted = hashlib.md5(image, usedforsecurity=False).hexdigest()
    attempted = False
    for baud in bauds:
        print(f'\n{port}  |  {baud} baud  |  TamaNest {version}  |  {len(image):,} bytes')
        try:
            with cmds.detect_chip(port=port, baud=115200, connect_attempts=3) as rom:
                esp = rom
                verified = False
                try:
                    if esp.CHIP_NAME != 'ESP32-S3':
                        raise Stop('O dispositivo selecionado nao e um ESP32-S3.')
                    if (esp.secure_download_mode or esp.get_secure_boot_enabled()
                            or esp.get_flash_encryption_enabled()):
                        raise Stop('Dispositivo protegido. Gravacao de desenvolvimento indisponivel.')
                    esp = cmds.run_stub(rom)
                    if baud != 115200:
                        esp.change_baud(baud)
                    cmds.attach_flash(esp)

                    def read(address, length):
                        block = cmds.read_flash(esp, address, length, no_progress=True)
                        if not block or len(block) != length:
                            raise OSError('Resposta USB incompleta.')
                        return block

                    onboard = read(TABLE_POS, len(table))
                    if onboard != table:
                        raise Stop('Layout da placa diferente do build. Tabela, bootloader e dados preservados.')
                    slot = selected_slot(read(OTA_POS, 2 * SECTOR))
                    address = SLOTS[slot]
                    installed = header(read(address, 256), project=project)
                    print(f'Instalado: {installed} | ota_{slot} | 0x{address:X} | somente aplicativo')
                    actual = esp.flash_md5sum(address, len(image)).lower()
                    if actual == wanted:
                        print('[OK] O aparelho ja contem este firmware. Nenhuma escrita necessaria.')
                    else:
                        options = flash_options(previous, image, actual)
                        attempted = True
                        print('Gravando... mantenha o cabo conectado ate a verificacao.')
                        cmds.write_flash(esp, [(address, image)], **options)
                        if esp.flash_md5sum(address, len(image)).lower() != wanted:
                            raise Stop('A verificacao do firmware falhou.')
                        print('[OK] Firmware gravado e verificado.')
                    verified = True
                finally:
                    # Evita mandar iniciar um aplicativo que acabou de falhar na escrita.
                    if not attempted or verified:
                        try:
                            cmds.reset_chip(esp, 'hard-reset')
                        except Exception:
                            print('Reinicie o aparelho pelo botao RESET.')
            return
        except (Exception, KeyboardInterrupt) as exc:
            if attempted:
                retry = 'FAST_UPDATE_LCD.cmd' if project == 'tamanest_lcd154' else '02_FLASH_AUTO.cmd'
                raise Stop(f'A gravacao nao foi confirmada: {exc}. '
                           f'Mantenha o cabo conectado e repita {retry} em modo BOOT.') from exc
            if isinstance(exc, (Stop, KeyboardInterrupt)):
                raise
            if baud == bauds[-1]:
                raise Stop(f'Falha de conexao com {port}: {exc}. Feche o monitor serial e confira BOOT/RESET.') from exc
            print('Falha antes da gravacao. Tentando velocidade menor...', exc)
            time.sleep(1.0)
    raise Stop('Nao foi possivel gravar.')
