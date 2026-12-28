"""Localiza o ESP-IDF oficial. A instalacao so ocorre em 00_PREPARAR."""
from pathlib import Path
import os
import re
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
HOME = Path.home()
DEFAULT_SDK = HOME / 'esp' / 'esp-idf-v6.1'
RELEASE = 'fff9895c82d744c7237be8847347bdd1b07c6643'
IDF_URL = 'https://github.com/espressif/esp-idf.git'
ACTIONS = ('setup', 'build', 'flash', 'both', 'fast', 'fast_lcd', 'build_amoled', 'build_lcd')


def is_idf61(folder):
    try:
        ver = (folder / 'tools/cmake/version.cmake').read_text(encoding='utf-8')
    except OSError:
        return False
    return (all((folder / path).is_file() for path in ('install.bat', 'export.bat', 'tools/idf.py'))
            and re.search(r'set\(IDF_VERSION_MAJOR\s+6\)', ver) is not None
            and re.search(r'set\(IDF_VERSION_MINOR\s+1\)', ver) is not None)


def locations():
    if os.environ.get('IDF_PATH'):
        yield Path(os.environ['IDF_PATH'])
    yield DEFAULT_SDK
    script = shutil.which('idf.py')
    if script:
        yield Path(script).resolve().parents[1]
    tools = Path(os.environ.get('IDF_TOOLS_PATH') or HOME / '.espressif')
    for base in (HOME / 'esp', tools, Path('C:/Espressif'), HOME / 'Espressif', HOME / '.espressif'):
        yield base / 'esp-idf'
        for pattern in ('v6.1*/esp-idf', 'frameworks/esp-idf-v6.1*',
                        'frameworks/v6.1*/esp-idf', 'esp-idf-v6.1*'):
            yield from sorted(base.glob(pattern), reverse=True)


def install_sdk():
    # Use a new, dedicated SDK folder. Never pull over a user's checkout.
    dest = DEFAULT_SDK
    dest.parent.mkdir(parents=True, exist_ok=True)
    if dest.exists():
        raise RuntimeError(f'Pasta ocupada por outro SDK: {dest}. Informe TN_IDF_PATH para usar o ESP-IDF 6.1.')
    print(f'Baixando ESP-IDF oficial v6.1 em {dest} ...')
    subprocess.run(['git', 'clone', '--depth', '1', '--branch', 'v6.1',
                    '--single-branch', IDF_URL, str(dest)], check=True)
    if revision(dest) != RELEASE:
        raise RuntimeError('O download nao corresponde ao commit oficial do ESP-IDF v6.1.')
    return dest


def revision(sdk):
    return subprocess.check_output(['git', '-C', str(sdk), 'rev-parse', 'HEAD'], text=True).strip()


def ensure_modules(sdk):
    # Can resume an interrupted submodule download, without switching existing SDKs.
    if sdk != DEFAULT_SDK or not (sdk / '.git').is_dir():
        return
    if revision(sdk) != RELEASE:
        print('Usando ESP-IDF 6.1 existente. Os submodulos foram mantidos.')
        return
    subprocess.run(['git', '-C', str(sdk), 'submodule', 'update', '--init',
                    '--recursive', '--jobs', '4', '--depth', '1'], check=True)


def main(action):
    if action not in ACTIONS:
        raise RuntimeError('Acao desconhecida.')
    required = ['CMakeLists.txt', 'main/main.c', 'partitions.csv', 'sdkconfig.defaults']
    if action not in ('fast_lcd', 'build_lcd'):
        required.append('bsp/esp32_s3_touch_amoled_2_16/CMakeLists.txt')
    if action in ('build', 'fast_lcd', 'build_lcd'):
        required.extend(('bsp/esp32_s3_touch_lcd_1_54/CMakeLists.txt', 'bsp/sdkconfig.defaults.lcd154'))
    for rel in required:
        if not (ROOT / rel).is_file():
            raise RuntimeError(f'Falta {rel}. Extraia o pacote completo na raiz do projeto.')
    env = os.environ.copy()
    paths = [str(Path(sys.executable).parent)]
    for key in ('ProgramFiles', 'LOCALAPPDATA'):
        if env.get(key):
            paths.extend([str(Path(env[key]) / suffix) for suffix in ('Git/cmd','Programs/Git/cmd')])
    os.environ['PATH'] = env['PATH'] = os.pathsep.join(paths + [env.get('PATH', '')])
    if not shutil.which('git'):
        raise RuntimeError('Instale Git para Windows (winget install --id Git.Git -e) e reabra 00_PREPARAR.cmd.')
    custom = env.get('TN_IDF_PATH')
    if custom:
        sdk = Path(custom).expanduser().resolve()
        if not is_idf61(sdk):
            raise RuntimeError(f'TN_IDF_PATH nao aponta para ESP-IDF 6.1: {sdk}')
    else:
        sdk = next((p for p in locations() if is_idf61(p)), None)
        if sdk is None:
            if action != 'setup':
                raise RuntimeError('ESP-IDF 6.1 ausente. Rode 00_PREPARAR.cmd uma vez.')
            sdk = install_sdk()
    sdk = sdk.resolve()
    inherited = env.get('IDF_PYTHON_ENV_PATH')
    if inherited and (not (Path(inherited) / 'Scripts/python.exe').is_file()
                      or (env.get('IDF_PATH') and Path(env['IDF_PATH']).resolve() != sdk)):
        env.pop('IDF_PYTHON_ENV_PATH', None)
    if action == 'setup':
        ensure_modules(sdk)
    if not is_idf61(sdk):
        raise RuntimeError('SDK incompleto. Verifique a instalacao ESP-IDF v6.1.')
    env['TN_FRAMEWORK'] = str(sdk)
    env['IDF_TARGET'] = 'esp32s3'
    print('SDK:', sdk)
    cmd = [env.get('COMSPEC', 'cmd.exe'), '/d', '/c', r'amoled216\iniciar.cmd', '_idf', action]
    return subprocess.run(cmd, cwd=ROOT, env=env).returncode


if __name__ == '__main__':
    try:
        sys.exit(main(sys.argv[1]))
    except KeyboardInterrupt:
        sys.exit(130)
    except (RuntimeError, OSError, subprocess.CalledProcessError) as error:
        print('[ERRO]', error)
        sys.exit(1)
