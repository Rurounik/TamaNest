"""Reproducible AMOLED R45 build; never performs USB writes."""
from pathlib import Path
import hashlib, json, os, re, subprocess, sys
import update_auto_amoled as u
ROOT=Path(__file__).resolve().parent
BUILD=u.BUILD
PROJECT='tamanest_amoled216_r45'
VERSION=u.EXPECTED_APP_VERSION
APP_SLOT_SIZE=0x300000
CONFIG_SCHEMA=4
DESCRIPTOR_OBJECT=Path("esp-idf/esp_app_format/CMakeFiles/__idf_esp_app_format.dir/esp_app_desc.c.obj")
DESC_FLAGS=("CONFIG_APP_PROJECT_VER_FROM_CONFIG","CONFIG_APP_EXCLUDE_PROJECT_VER_VAR","CONFIG_APP_EXCLUDE_PROJECT_NAME_VAR")
PIX_UNITS=('pix_cart.c','core/pix_cpu.c','core/pix_machine.c','core/pix_hw.c',
           'core/pix_ppu.c','core/pix_audio.c','core/pix_state.c')
DMC_UNITS=('dmc.cpp','gpce4.cpp','st7735.cpp','isa/unsp_amalgam.cpp')
REQUIRED=('vintage_v3cpu.c','vintage_uracpu.c','vintage_t7.c','vintage_t7_cpu.c',
          'vintage_t7_memory.c','vintage_t7_eeprom.c','vintage_t7_sound.c',
          'vintage_figure_data.c','vintage_tn_t7_port.c','vintage_mini191x.c',
          'vintage_dpower_port.cpp','pmmini_core.c','devil_bridge.cpp',
          'MinxAudio_enhanced08.c','PokeMini_psram07.c')
def run(*args,cwd=ROOT):
    args=list(map(str,args));print('>',subprocess.list2cmdline(args),flush=True)
    subprocess.run(args,cwd=cwd,check=True)
def fingerprint():
    files=[ROOT/'CMakeLists.txt',ROOT/'partitions.csv',ROOT/'sdkconfig.defaults',ROOT/'dependencies.lock']
    files += [p for d in ('main','bsp','components') for p in (ROOT/d).rglob('*')
              if p.is_file() and (p.name in ('CMakeLists.txt','Kconfig','Kconfig.projbuild','idf_component.yml') or p.suffix in ('.cmake','.lf'))]
    config=ROOT/'sdkconfig.amoled216'
    if config.exists():files.append(config)
    result={p.relative_to(ROOT).as_posix():u.digest(p.read_bytes()) for p in sorted(files)}
    result.update({"__configure_schema__":CONFIG_SCHEMA,"__firmware_version__":VERSION})
    return result

def enforce_descriptor_config():
    """Only normalize SDK settings that would hide or override the app identity."""
    config=ROOT/'sdkconfig.amoled216'
    if not config.is_file():return
    before=config.read_text(encoding='utf-8')
    text=before
    for flag in DESC_FLAGS:
        text=re.sub(r'^'+flag+r'=y[ \t]*$', '# '+flag+' is not set', text, flags=re.M)
    text=re.sub(r'^CONFIG_APP_PROJECT_VER=.*(?:\n|$)', '',text,flags=re.M)
    if text!=before:
        config.write_text(text,encoding='utf-8')
        print('Normalized only app descriptor version/name settings in sdkconfig.amoled216.',flush=True)

def enforce_peer_config():
    """Existing R03 sdkconfig must gain central, observer, GATT client roles.
    Do not replace the user's build configuration or cache."""
    config=ROOT/'sdkconfig.amoled216'
    if not config.is_file():return
    before=config.read_text(encoding='utf-8')
    text=before
    for flag in ("CONFIG_BT_NIMBLE_ROLE_CENTRAL","CONFIG_BT_NIMBLE_ROLE_OBSERVER","CONFIG_BT_NIMBLE_GATT_CLIENT"):
        pat=r'^(?:# '+flag+r' is not set|'+flag+r'=[yn])$'
        text,n=re.subn(pat,flag+'=y',text,flags=re.M)
        if not n:text=text.rstrip()+'\n'+flag+'=y\n'
        # IDF emits deprecated compatibility aliases at the end of sdkconfig.
        alias=flag.replace('CONFIG_BT_NIMBLE_','CONFIG_NIMBLE_')
        text=re.sub(r'^(?:# '+alias+r' is not set|'+alias+r'=[yn])$',alias+'=y',text,flags=re.M)
    if text!=before:
        config.write_text(text,encoding='utf-8')
        print("Enabled BLE central/observer/GATT client for automatic NestIR.",flush=True)

def graph_identity_ok():
    try:
        desc=json.loads((BUILD/'project_description.json').read_text(encoding='utf-8'))
        cache=(BUILD/'CMakeCache.txt').read_text(encoding='utf-8')
    except (OSError,ValueError):return False
    return (desc.get('project_name')==PROJECT and desc.get('project_version')==VERSION
            and desc.get('target')=='esp32s3'
            and bool(re.search(r'^TAMANEST_VER:[^=]+='+re.escape(VERSION)+r'$',cache,re.M)))

def verify_graph():
    u.require(graph_identity_ok(),f'Configured project/version does not match {PROJECT} {VERSION}; inspect project_description.json and sdkconfig.amoled216')
    cache=(BUILD/'CMakeCache.txt').read_text(encoding='utf-8',errors='replace')
    u.require(re.search(r'^CMAKE_SUPPRESS_REGENERATION:[^=]+=(?:ON|TRUE|1)$',cache,re.M),'CMake regeneration guard inactive')
    graph=(BUILD/'build.ninja').read_text(encoding='utf-8',errors='replace')
    u.require(not re.search(r'^build [^\n]*:\s*RERUN_CMAKE(?:\s|$)',graph,re.M),'Automatic regeneration remains enabled')
    print(f'Configured app: {PROJECT} {VERSION}',flush=True)

def configure(args,force=False):
    stamp=BUILD/'configure_amoled.json'
    enforce_descriptor_config()
    enforce_peer_config()
    try:old=json.loads(stamp.read_text(encoding='utf-8'))
    except (OSError,ValueError):old=None
    graph=all((BUILD/n).is_file() for n in ('build.ninja','CMakeCache.txt','compile_commands.json','project_description.json'))
    if force or not graph or old!=fingerprint() or not graph_identity_ok():
        print('Configuring AMOLED build; preserving build/cache directory.',flush=True)
        run(*args,'reconfigure')
        verify_graph()
        config=ROOT/'sdkconfig.amoled216'
        if config.exists():
            cfg=config.read_text(encoding='utf-8')
            for flag in ("CONFIG_BT_NIMBLE_ROLE_CENTRAL","CONFIG_BT_NIMBLE_ROLE_OBSERVER","CONFIG_BT_NIMBLE_GATT_CLIENT"):
                u.require(re.search(r'^'+flag+r'=y$',cfg,re.M),"Missing BLE role after configure: "+flag)
        stamp.write_text(json.dumps(fingerprint(),indent=2),encoding='utf-8')
    else:
        print('Cached AMOLED Ninja graph reused.',flush=True)
        verify_graph()

def read_app(app):
    raw,ver=u.image(app.read_bytes())
    print(f'App descriptor: {PROJECT}, actual version={ver!r}, expected={VERSION!r}; size={len(raw):#x}/{APP_SLOT_SIZE:#x}',flush=True)
    u.require(len(raw)<=APP_SLOT_SIZE,f'App exceeds 3 MiB slot: {len(raw):#x} bytes')
    return raw,ver

def compile_app(args):
    app=BUILD/(PROJECT+'.bin')
    run('ninja','all',cwd=BUILD)
    raw,ver=read_app(app)
    if ver!=VERSION:
        print('App descriptor version mismatch; retrying once with a targeted descriptor rebuild.',flush=True)
        configure(args,force=True)
        obj=BUILD/DESCRIPTOR_OBJECT
        # This is one generated object, not an SDK source or a cache directory.
        # On a fresh graph Ninja will build it if absent.
        obj.unlink(missing_ok=True)
        run('ninja','all',cwd=BUILD)
        raw,ver=read_app(app)
    u.require(ver==VERSION,f'Wrong firmware version after targeted rebuild: found {ver!r}, expected {VERSION!r}. No flash was started.')
    return raw,ver
def verify_provider():
    rows=json.loads((BUILD/'compile_commands.json').read_text(encoding='utf-8'))
    paths=[row['file'].replace('\\','/').lower() for row in rows]
    u.require(not any('/main/classic/' in p or p.endswith('/main/classic_game.c') for p in paths),
              'Retired Wavie Classic engine registered')
    ours=[p for p in paths if '/main/our_classics/' in p]
    m=(BUILD/(PROJECT+'.map')).read_text(encoding='utf-8',errors='replace')
    for name in DMC_UNITS:
        u.require(any(p.endswith('/components/dmc/'+name) for p in paths),
                  'Missing Digimon Color source: '+name)
        u.require(Path(name).name+'.obj' in m, 'Missing linked Digimon Color object: '+name)
    for name in PIX_UNITS:
        u.require(sum(p.endswith('/components/pix/'+name) for p in paths)==1,
                  'Missing/duplicate PIX source: '+name)
        u.require(Path(name).name+'.obj' in m, 'Missing linked PIX object: '+name)
    for name in REQUIRED:
        u.require(sum(p.endswith('/'+name.lower()) for p in ours)==1,
                  'Missing/duplicate Classics compile unit: '+name)
        u.require(name+'.obj' in m,'Missing linked Classic object: '+name)
    u.require('libmain.a(classic_game.c.obj)' not in m and 'libmain.a(friends_link.c.obj)' not in m,
              'Retired provider linked')
    for name in ('t18_game.c','t18_ble.c','t18_nest_link.c','mix_now.c','mix_air.c','tn4u_ble.c','jpg_thumb.c'):
        u.require(any(p.endswith('/'+name) for p in paths),'Missing original shared/Color unit: '+name)
    for obj in ('t18_nest_link.c','mix_now.c','mix_air.c','t18_ble.c'):
        u.require(obj+'.obj' in m, 'Missing ESP-NOW / App object: '+obj)
    u.require('nest_bt_budget.c.obj' not in m and '__wrap_esp_bt_controller_init' not in m,
              'Obsolete Nest BLE controller wrapper linked')
    u.require('--wrap=esp_bt_controller_init' not in (BUILD/'build.ninja').read_text(encoding='utf-8',errors='replace'),
              'Obsolete BLE controller override in cached build')
    for board in ('esp32_s3_touch_amoled_2_16.c',):
        u.require(any(p.endswith('/'+board) for p in paths),'AMOLED BSP not compiled')
    u.require(not any(p.endswith('/esp32_s3_touch_lcd_1_54.c') for p in paths),'Wrong board compiled')
    print('Classics ownership verified:',len(ours),'objects; AMOLED BSP; original Color paths')
def build():
    sdk=Path(os.environ['IDF_PATH']);idf=sdk/'tools/idf.py'
    v=subprocess.check_output([sys.executable,str(idf),'--version'],text=True).strip()
    u.require(re.search(r'ESP-IDF v6\.1(?:\.0)?(?:\s|$)',v),f'Expected ESP-IDF 6.1: {v}')
    # Same official SDK commit used by the LCD R45 scripts. Refuse modified tracked SDK.
    def git(*args):return subprocess.check_output(['git','-C',str(sdk),*args],text=True).strip()
    u.require(git('rev-parse','HEAD')=='fff9895c82d744c7237be8847347bdd1b07c6643','Wrong official ESP-IDF 6.1 commit')
    u.require(not git('status','--porcelain','--untracked-files=no'),'SDK tracked files changed')
    print(v)
    u.require(not (ROOT/'main/classic').exists() and not (ROOT/'main/classic_game.c').exists(),'Retired Classics source present')
    BUILD.mkdir(exist_ok=True)
    validated=BUILD/'validated_app.json'
    validated.unlink(missing_ok=True)
    args=[sys.executable,idf,'-B',BUILD,'-D','IDF_TARGET=esp32s3','-D','TAMANEST_BOARD=amoled216',
          '-D','SDKCONFIG=sdkconfig.amoled216','-D','CMAKE_SUPPRESS_REGENERATION=ON',
          '-D',f'TAMANEST_VER:STRING={VERSION}']
    configure(args)
    raw,ver=compile_app(args)
    app=BUILD/(PROJECT+'.bin')
    verify_provider()
    u.require(u.table((BUILD/'partition_table/partition-table.bin').read_bytes())==u.layout(0x300000),'Wrong build partition table')
    data=json.loads((BUILD/'flasher_args.json').read_text())
    expected={0:'bootloader/bootloader.bin',0x8000:'partition_table/partition-table.bin',0x10000:PROJECT+'.bin',0x610000:'ota_data_initial.bin'}
    u.require({int(k,0):v.replace('\\','/') for k,v in data['flash_files'].items()}==expected,'Unexpected flash map')
    full=BUILD/(PROJECT+'_full.bin')
    run(sys.executable,'-m','esptool','--chip','esp32s3','merge-bin','-o',full.name,'@flash_args',cwd=BUILD)
    merged=full.read_bytes()
    u.require(len(merged)<=0x1000000,'Merged image exceeds flash capacity')
    for offset,file in expected.items():
        if offset:
            b=(BUILD/file).read_bytes();u.require(merged[offset:offset+len(b)]==b,'Merged segment differs: '+file)
    validated.write_text(json.dumps({'project':PROJECT,'version':ver,'sha256':u.digest(raw),'bytes':len(raw)},indent=2))
    print('BUILD VALIDATED:',app,'\nRecovery artifact (NOT flashed by updater):',full)
def main():
    if sys.argv[1:]!=['build']:raise RuntimeError('Usage: amoled_build.py build')
    lock=u.acquire_lock(ROOT)
    try:build()
    finally:
        if lock is not None:lock.close()
if __name__=='__main__':
    try:main()
    except Exception as e:print('STOP:',e,file=sys.stderr);raise SystemExit(1)
