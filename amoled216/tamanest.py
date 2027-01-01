"""Build incremental e atualizacao USB do TamaNest para AMOLED 2.16 e LCD 1.54."""
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import time

from ambiente import ACTIONS, ROOT, is_idf61
from gravador import (OTA_POS, SECTOR, SLOTS, TABLE_POS, Stop, check_image,
                      check_table, find_port, program, speeds)


class Target:
    def __init__(self, board, label, project, source):
        self.board = board
        self.label = label
        self.project = project
        self.source = source
        self.build = ROOT / 'build' / board
        self.app = self.build / (project + '.bin')
        self.table = self.build / 'partition_table' / 'partition-table.bin'
        self.config = self.build / 'sdkconfig'
        self.receipt = self.build / 'ultimo_build.sha256'
        self.merged = self.build / 'merged-binary.bin'
        self.export = ROOT / 'build' / 'ESPConnect' / f'TamaNest_{board.upper()}.bin'


AMOLED = Target('amoled216', 'AMOLED 2.16', 'tamanest', ROOT)
LCD = Target('lcd154', 'LCD 1.54', 'tamanest_lcd154', ROOT / 'build' / 'src154')


def sync_lcd_sources():
    """O gerenciador do IDF usa managed_components e dependencies.lock por projeto.
    Isole os drivers da LCD sem alterar o projeto nem o cache da AMOLED.
    """
    src = LCD.source
    marker = src / '.tamanest-lcd'
    if src.resolve() != src or (src.exists() and not marker.is_file() and any(src.iterdir())):
        raise Stop(f'Pasta de cache LCD ocupada: {src}')
    src.mkdir(parents=True, exist_ok=True)
    if not marker.exists():
        marker.touch()
    files = [ROOT / name for name in ('CMakeLists.txt', 'partitions.csv', 'sdkconfig.defaults')]
    for name in ('main', 'components', 'bsp'):
        files.extend(p for p in (ROOT / name).rglob('*') if p.is_file())
    for path in files:
        dest = src / path.relative_to(ROOT)
        data = path.read_bytes()
        # Preservar o timestamp dos fontes iguais para o Ninja reaproveitar objetos.
        if not dest.is_file() or dest.read_bytes() != data:
            dest.parent.mkdir(parents=True, exist_ok=True)
            dest.write_bytes(data)
    # Uma remocao no projeto tambem deve chegar ao cache da LCD.
    for name in ('main', 'components', 'bsp'):
        for path in (src / name).rglob('*'):
            if path.is_file() and not (ROOT / path.relative_to(src)).is_file():
                path.unlink()


def active_sdk():
    sdk = Path(os.environ.get('IDF_PATH', '')).resolve()
    if sdk != Path(os.environ['TN_FRAMEWORK']).resolve() or not is_idf61(sdk):
        raise Stop('Ambiente ESP-IDF divergente. Rode 00_PREPARAR.cmd.')
    return sdk


def serial_api():
    from importlib.metadata import version
    from esptool import cmds
    from serial.tools import list_ports
    if version('esptool').split('.')[0] != '5':
        raise Stop('Use o esptool 5.x do ESP-IDF 6.1. Execute 00_PREPARAR.cmd.')
    return cmds, list_ports


def project_meta(target):
    meta = json.loads((target.build / 'project_description.json').read_text(encoding='utf-8'))
    if (meta.get('project_name') != target.project or meta.get('target') != 'esp32s3'
            or meta.get('app_bin') != target.app.name or Path(meta['project_path']).resolve() != target.source
            or Path(meta['config_file']).resolve() != target.config):
        raise Stop(f'Build incompativel com este projeto {target.label}.')
    return meta


def validate_build(target=AMOLED):
    project_meta(target)
    config = dict(line.split('=', 1) for line in target.config.read_text(encoding='utf-8').splitlines()
                  if line.startswith('CONFIG_') and '=' in line)
    if ((config.get('CONFIG_TAMANEST_BOARD_LCD154') == 'y') != (target is LCD)
            or config.get('CONFIG_IDF_TARGET') != '"esp32s3"'
            or config.get('CONFIG_PARTITION_TABLE_CUSTOM') != 'y'
            or int(config.get('CONFIG_PARTITION_TABLE_OFFSET', '0'), 0) != 0x8000):
        raise Stop(f'Configuracao de placa ou particoes incompativel com a {target.label}.')
    table = target.table.read_bytes()
    check_table(table)
    image = target.app.read_bytes()
    check_image(image, project=target.project)
    return image, table


def fast_cache(sdk, target=AMOLED):
    # O Ninja precisa pertencer ao mesmo projeto, SDK, placa e interpretador.
    if not all((target.build / name).is_file() for name in ('build.ninja', 'CMakeCache.txt', 'sdkconfig')):
        return False
    try:
        meta = project_meta(target)
        cache = (target.build / 'CMakeCache.txt').read_text(encoding='utf-8').splitlines()
        for line in cache:
            if line.startswith('PYTHON:') and Path(line.partition('=')[2]).resolve() != Path(sys.executable).resolve():
                return False
            if line.startswith('CMAKE_HOME_DIRECTORY:') and Path(line.partition('=')[2]).resolve() != target.source:
                return False
            if line.startswith('TAMANEST_BOARD:') and line.partition('=')[2] != target.board:
                return False
        lcd = 'CONFIG_TAMANEST_BOARD_LCD154=y' in target.config.read_text(encoding='utf-8').splitlines()
        return (Path(meta['build_dir']).resolve() == target.build
                and Path(meta['idf_path']).resolve() == sdk
                and lcd == (target is LCD))
    except (OSError, Stop, KeyError, ValueError, TypeError):
        return False


def export_espconnect(target, image, table):
    """Combina os quatro arquivos do build local sem acessar a porta serial."""
    from esptool import cmds

    # A tabela validada em validate_build() identifica o layout da Wavie.
    # Verifique tambem o mapa gerado pelo IDF antes de criar a imagem em 0x0.
    boot_path = target.build / 'bootloader' / 'bootloader.bin'
    ota_path = target.build / 'ota_data_initial.bin'
    meta = json.loads((target.build / 'flasher_args.json').read_text(encoding='utf-8'))
    files = {int(k, 0): target.build / v for k, v in meta['flash_files'].items()}
    expected = {0: boot_path, TABLE_POS: target.table, SLOTS[0]: target.app, OTA_POS: ota_path}
    if files != expected or meta['extra_esptool_args']['chip'] != 'esp32s3':
        raise Stop(f'Mapa do ESP-IDF incompativel com o BIN completo da {target.label}.')
    boot = boot_path.read_bytes()
    if (not 56 <= len(boot) <= TABLE_POS or boot[0] != 0xE9 or boot[12:14] != b'\x09\x00'
            or boot[23] != 1 or hashlib.sha256(boot[:-32]).digest() != boot[-32:]):
        raise Stop('Bootloader ESP32-S3 ausente, incompleto ou invalido.')
    ota = ota_path.read_bytes()
    if ota != b'\xff' * (2 * SECTOR):
        raise Stop('Dados iniciais de OTA invalidos para iniciar pelo slot ota_0.')

    # Preserve os parametros de flash ja gravados pelo IDF no bootloader.
    parts = [(0, boot), (TABLE_POS, table), (SLOTS[0], image), (OTA_POS, ota)]
    tmp = target.merged.with_suffix('.bin.tmp')
    try:
        cmds.merge_bin(parts, chip='esp32s3', output=str(tmp), format='raw')
        data = tmp.read_bytes()
        if len(data) != OTA_POS + len(ota) or any(
                data[pos:pos + len(blob)] != blob for pos, blob in parts):
            raise Stop('Falha ao verificar os componentes do BIN completo.')
        tmp.replace(target.merged)
    finally:
        tmp.unlink(missing_ok=True)


def migrate_log_default(config):
    # Existing R69 build directories have an already generated sdkconfig.
    # Apply the new default only to the old INFO choice. Let Kconfig
    # regenerate the numeric values. Keep every other board setting.
    if not config.is_file():
        return
    original = config.read_bytes()
    if b'CONFIG_LOG_DEFAULT_LEVEL_INFO=y' not in original.splitlines():
        return
    lines = []
    for line in original.splitlines(keepends=True):
        if line.startswith((b'CONFIG_LOG_DEFAULT_LEVEL=', b'CONFIG_LOG_MAXIMUM_LEVEL=')):
            continue
        if line.strip() == b'# CONFIG_LOG_DEFAULT_LEVEL_WARN is not set':
            continue
        lines.append(line.replace(b'CONFIG_LOG_DEFAULT_LEVEL_INFO=y', b'CONFIG_LOG_DEFAULT_LEVEL_WARN=y'))
    temp = config.with_name(config.name + '.r70.tmp')
    temp.write_bytes(b''.join(lines))
    temp.replace(config)


def migrate_r83(config):
    """Apply the R83 size defaults once in existing build directories."""
    if not config.is_file():
        return
    original = config.read_bytes()
    lines = original.splitlines()
    required = (b'CONFIG_COMPILER_OPTIMIZATION_ASSERTIONS_SILENT=y',
                b'CONFIG_WS_TRANSPORT=y', b'CONFIG_WS_BUFFER_SIZE=4096')
    if all(x in lines for x in required):
        return
    nl = b'\r\n' if b'\r\n' in original else b'\n'
    keep = [x for x in lines if not x.removeprefix(b'# ').startswith(
        (b'CONFIG_COMPILER_OPTIMIZATION_ASSERTION', b'CONFIG_WS_TRANSPORT', b'CONFIG_WS_BUFFER_SIZE'))]
    temp = config.with_suffix('.r83.tmp')
    temp.write_bytes(nl.join([*keep, *required]) + nl)
    temp.replace(config)


def migrate_r85(config):
    """Align cached configs with the certificate bundle used in a clean build."""
    if not config.is_file():
        return False
    original = config.read_bytes()
    lines = original.splitlines()
    name = b'CONFIG_MBEDTLS_CERTIFICATE_BUNDLE_CROSS_SIGNED_VERIFY'
    required = name + b'=y'
    keep = [line for line in lines if line != b'# ' + name + b' is not set'
            and not line.startswith(name + b'=')]
    if len(keep) == len(lines)-1 and required in lines:
        return False
    nl = b'\r\n' if b'\r\n' in original else b'\n'
    temp = config.with_suffix('.r85.tmp')
    temp.write_bytes(nl.join([*keep, required]) + nl)
    temp.replace(config)
    return True


def migrate_room_sha(config):
    """Use software SHA on both boards, including existing incremental builds."""
    if not config.is_file():
        return False
    original = config.read_bytes()
    lines = original.splitlines()
    key = b'CONFIG_MBEDTLS_HARDWARE_SHA'
    off = b'# ' + key + b' is not set'
    keep = [line for line in lines if line != off and not line.startswith(key + b'=')]
    if len(keep) == len(lines)-1 and off in lines:
        return False
    nl = b'\r\n' if b'\r\n' in original else b'\n'
    temp = config.with_suffix('.r91.tmp')
    temp.write_bytes(nl.join([*keep, off]) + nl)
    temp.replace(config)
    return True


def migrate_r109(config):
    """Reconfigure both existing build directories once, including FAST_UPDATE."""
    if not config.is_file():
        return False
    original = config.read_bytes()
    keys = (b'CONFIG_PM_POWER_DOWN_CPU_IN_LIGHT_SLEEP',
            b'CONFIG_PM_RESTORE_CACHE_TAGMEM_AFTER_LIGHT_SLEEP',
            b'CONFIG_ESP_SLEEP_FLASH_LEAKAGE_WORKAROUND',
            b'CONFIG_ESP_SLEEP_PSRAM_LEAKAGE_WORKAROUND',
            b'CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL')
    wanted = [keys[0] + b'=y', keys[1] + b'=y',
              keys[2] + b'=y', keys[3] + b'=y', keys[4] + b'=1024']
    rows = original.splitlines()
    names = {k for k in keys}
    keep = [line for line in rows if line.removeprefix(b'# ').split(b'=',1)[0].split(b' ',1)[0] not in names]
    if len(rows) - len(keep) == len(keys) and all(line in rows for line in wanted):
        return False
    nl = b'\r\n' if b'\r\n' in original else b'\n'
    tmp = config.with_suffix('.r109.tmp')
    tmp.write_bytes(nl.join(keep + wanted) + nl)
    tmp.replace(config)
    return True


def migrate_r111(config):
    """Omit the IDF error string table on pre-existing local builds too."""
    if not config.is_file():
        return False
    data = config.read_bytes()
    key = b'CONFIG_ESP_ERR_TO_NAME_LOOKUP'
    wanted = b'# ' + key + b' is not set'
    rows = data.splitlines()
    old = [row for row in rows if row.startswith((key + b'=', b'# ' + key + b' '))]
    if old == [wanted]:
        return False
    nl = b'\r\n' if b'\r\n' in data else b'\n'
    tmp = config.with_suffix('.r111.tmp')
    tmp.write_bytes(nl.join([row for row in rows if row not in old]+[wanted,b'']))
    tmp.replace(config)
    return True


def build(sdk, fast=False, *, full=False, target=AMOLED):
    target.build.mkdir(parents=True, exist_ok=True)
    # Falha ou interrupcao do Ninja nao pode liberar um .bin de outra compilacao.
    target.receipt.unlink(missing_ok=True)
    if target is LCD:
        sync_lcd_sources()
    if migrate_r111(target.config):
        fast = False
    if migrate_r109(target.config):
        fast = False
    if migrate_room_sha(target.config):
        fast = False
    migrate_log_default(target.config)
    migrate_r83(target.config)
    if migrate_r85(target.config):
        fast = False  # regenerate the IDF configuration after a one-time migration
    args = [sys.executable, str(sdk / 'tools/idf.py'), '-B', str(target.build), '-G', 'Ninja',
            '-DIDF_TARGET=esp32s3', '-DTAMANEST_BOARD=' + target.board,
            '-DSDKCONFIG=' + target.config.as_posix()]
    # O CMake da Wavie acrescenta bsp/sdkconfig.defaults.lcd154 no projeto LCD.
    if target is AMOLED:
        args.append('-DSDKCONFIG_DEFAULTS=' + (ROOT / 'sdkconfig.defaults').as_posix())
    if shutil.which('ccache'):
        args.append('--ccache')
    args.append('build')
    env = dict(os.environ, IDF_TARGET='esp32s3')
    if fast and fast_cache(sdk, target) and (ninja := shutil.which('ninja')):
        # O alvo partition-table apenas gera e valida o arquivo local.
        args = [ninja, '-C', str(target.build), 'app', 'partition-table']
        print('[FAST UPDATE] Ninja incremental | somente app e tabela local')
    else:
        if fast:
            print('[FAST UPDATE] Preparando o cache inicial com o ESP-IDF...')
        print(f'[BUILD] ESP32-S3 | {target.label} | Ninja incremental'
              + (' + ccache' if '--ccache' in args else ''))
    start = time.monotonic()
    subprocess.run(args, cwd=target.source, env=env, check=True)
    image, table = validate_build(target)
    if full:
        export_espconnect(target, image, table)
    target.receipt.write_text(hashlib.sha256(image).hexdigest(), encoding='ascii')
    print(f'[OK] {target.label} em {time.monotonic() - start:.1f} s. {len(image):,} bytes.')
    print('Aplicativo:', target.app)
    return image, table


def build_targets(sdk, targets):
    for target in targets:
        target.export.unlink(missing_ok=True)
        target.merged.unlink(missing_ok=True)
    for index, target in enumerate(targets, 1):
        print(f'[{index}/{len(targets)}] {target.label}')
        build(sdk, full=True, target=target)

    # Exporte apenas depois de validar todos os modelos selecionados.
    targets[0].export.parent.mkdir(parents=True, exist_ok=True)
    try:
        for target in targets:
            tmp = target.export.with_suffix('.bin.tmp')
            try:
                shutil.copyfile(target.merged, tmp)
                tmp.replace(target.export)
            finally:
                tmp.unlink(missing_ok=True)
    except BaseException:
        for target in targets:
            target.export.unlink(missing_ok=True)
        raise
    print('[ESPConnect] Selecione o BIN da sua placa e grave em 0x0:')
    for target in targets:
        print(f'  {target.label}: {target.export}')
    print('Atencao! A instalacao completa redefine configuracoes e slots OTA.')


def build_pair(sdk):
    build_targets(sdk, (AMOLED, LCD))


def last_build(target=AMOLED):
    if not target.receipt.is_file():
        raise Stop(f'Sem build valido para {target.label}. Execute 01_BUILD_INCREMENTAL.cmd.')
    image, table = validate_build(target)
    if hashlib.sha256(image).hexdigest() != target.receipt.read_text(encoding='ascii').strip():
        raise Stop('O binario mudou desde o ultimo build. Recompile antes de gravar.')
    return image, table


def main(action):
    if action not in ACTIONS:
        raise Stop('Acao desconhecida.')
    sdk = active_sdk()
    if action == 'setup':
        print('[2/2] Conferindo o ambiente...')
        subprocess.run([sys.executable, str(sdk / 'tools/idf.py'), '--version'], cwd=ROOT, check=True)
        for tool in ('ninja', 'cmake', 'xtensa-esp-elf-gcc'):
            if not shutil.which(tool):
                raise Stop(f'Ferramenta ausente no PATH do ESP-IDF: {tool}.')
        serial_api()
        print('[OK] ESP-IDF pronto. AMOLED: FAST_UPDATE.cmd | LCD: FAST_UPDATE_LCD.cmd')
        return
    if action == 'build':
        build_pair(sdk)
        return
    if action in ('build_amoled', 'build_lcd'):
        build_targets(sdk, (LCD if action == 'build_lcd' else AMOLED,))
        return
    target = LCD if action == 'fast_lcd' else AMOLED
    previous = None
    if action in ('fast', 'fast_lcd'):
        try:
            # Apenas em RAM. Nao cria backup de firmware no computador ou SD.
            previous, _ = last_build(target)
        except (OSError, Stop, ValueError, KeyError, TypeError):
            pass
        image, table = build(sdk, fast=True, target=target)
    elif action == 'both':
        image, table = build(sdk)
    elif action == 'flash':
        image, table = last_build()
    else:
        raise Stop('Acao sem gravacao USB.')
    cmds, list_ports = serial_api()
    port = find_port(list_ports)
    program(cmds, port, image, table, speeds(), previous=previous, project=target.project)


if __name__ == '__main__':
    try:
        main(sys.argv[1])
    except subprocess.CalledProcessError as exc:
        print(f'[ERRO] Build terminou com codigo {exc.returncode}. Nenhum flash iniciado.')
        sys.exit(1)
    except KeyboardInterrupt:
        print('Cancelado.')
        sys.exit(130)
    except Exception as exc:
        print(f'[ERRO] {exc}')
        sys.exit(1)
