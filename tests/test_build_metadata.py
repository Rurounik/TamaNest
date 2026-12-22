"""R03 regression: exact ESP32-S3 image parser, version checks and cache recovery.
Runs without hardware or ESP-IDF; Ninja and CMake are simulated in orchestration tests.
"""
import hashlib
import io
import json
from pathlib import Path
import struct
import sys
import tempfile
import unittest
from contextlib import redirect_stdout
from unittest.mock import patch
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
import amoled_build as b
import update_auto_amoled as u
from test_update_fast import partition_table

def app_image(version,project=b.PROJECT,size=0x1000):
    # ESP image header (24), segment header (8), app descriptor (256+).
    # Include standard checksum padding and appended SHA256.
    header=bytearray(24)
    header[0]=0xe9;header[1]=1;header[23]=1
    struct.pack_into('<H',header,12,9)
    payload=bytearray(size-68)
    struct.pack_into('<I',payload,0,0xabcd5432)
    payload[16:48]=version.encode('ascii').ljust(32,b'\0')
    payload[48:80]=project.encode('ascii').ljust(32,b'\0')
    checksum=0xef
    for v in payload:checksum^=v
    image=bytes(header)+struct.pack('<II',0x3c000020,len(payload))+payload
    end=(len(image)+16)&~15
    image=image.ljust(end-1,b'\0')+bytes([checksum])
    result=image+hashlib.sha256(image).digest()
    assert len(result)==size
    return result

class Metadata(unittest.TestCase):
    def setUp(self):
        temp=tempfile.TemporaryDirectory();self.addCleanup(temp.cleanup)
        self.root=Path(temp.name);self.build=self.root/'build-amoled216';self.build.mkdir()
        self.app=self.build/(b.PROJECT+'.bin')
        self.obj=self.build/b.DESCRIPTOR_OBJECT
        self.obj.parent.mkdir(parents=True);self.obj.write_bytes(b'stale descriptor object')
        self.keep=self.build/'unrelated_cached_object';self.keep.write_bytes(b'keep this')
        self.args=['idf.py','-D',f'TAMANEST_VER:STRING={b.VERSION}']
        for name in ('CMakeLists.txt','sdkconfig.defaults','partitions.csv','dependencies.lock'):
            (self.root/name).write_text(name)
        for obj,name,value in ((b,'ROOT',self.root),(b,'BUILD',self.build),(u,'BUILD',self.build)):
            ctx=patch.object(obj,name,value);ctx.start();self.addCleanup(ctx.stop)
        self.log=io.StringIO()
        ctx=redirect_stdout(self.log);ctx.__enter__();self.addCleanup(ctx.__exit__,None,None,None)

    def graph(self,version=b.VERSION,cache_ver=b.VERSION):
        (self.build/'project_description.json').write_text(json.dumps({
            'project_name':b.PROJECT,'project_version':version,'target':'esp32s3'
        }))
        (self.build/'CMakeCache.txt').write_text(
            f'CMAKE_SUPPRESS_REGENERATION:BOOL=ON\nTAMANEST_VER:STRING={cache_ver}\n')
        (self.build/'build.ninja').write_text('build all: phony\n')
        (self.build/'compile_commands.json').write_text('[]')
        (self.build/'configure_amoled.json').write_text(json.dumps(b.fingerprint()))

    def test_now_and_app_map_and_cached_override(self):
        self.graph()
        shared=('t18_game.c','t18_ble.c','t18_nest_link.c','mix_now.c','mix_air.c',
                'tn4u_ble.c','jpg_thumb.c','esp32_s3_touch_amoled_2_16.c')
        paths=['C:/Nest/main/our_classics/'+n for n in b.REQUIRED]
        paths.extend('C:/Nest/main/'+n for n in shared)
        paths.extend('C:/Nest/components/dmc/'+n for n in b.DMC_UNITS)
        paths.extend('C:/Nest/components/pix/'+n for n in b.PIX_UNITS)
        (self.build/'compile_commands.json').write_text(json.dumps([{'file':p} for p in paths]))
        m=self.build/(b.PROJECT+'.map')
        valid='\n'.join('libmain.a('+n+'.obj)' for n in b.REQUIRED+shared)
        for name in b.DMC_UNITS:
            valid+='\nlibdmc.a('+Path(name).name+'.obj)'
        for name in b.PIX_UNITS:
            valid+='\nlibpix.a('+Path(name).name+'.obj)'
        m.write_text(valid)
        b.verify_provider()
        for name in b.PIX_UNITS:
            m.write_text(valid.replace(Path(name).name+'.obj','removed'))
            with self.assertRaisesRegex(RuntimeError,'Missing linked PIX'):
                b.verify_provider()
        for name in b.DMC_UNITS:
            m.write_text(valid.replace(Path(name).name+'.obj','removed'))
            with self.assertRaisesRegex(RuntimeError,'Missing linked Digimon Color'):
                b.verify_provider()
        for name in ('mix_now.c','mix_air.c','t18_nest_link.c','t18_ble.c'):
            m.write_text(valid.replace(name+'.obj','removed'))
            with self.assertRaisesRegex(RuntimeError,'Missing ESP-NOW / App'):
                b.verify_provider()
        m.write_text(valid+'\nlibmain.a(nest_bt_budget.c.obj)')
        with self.assertRaisesRegex(RuntimeError,'Obsolete Nest BLE'):
            b.verify_provider()
        m.write_text(valid)
        (self.build/'build.ninja').write_text('flags = -Wl,--wrap=esp_bt_controller_init\n')
        with self.assertRaisesRegex(RuntimeError,'Obsolete BLE controller'):
            b.verify_provider()

    def test_log_size_and_version(self):
        raw=app_image(b.VERSION,size=0x26f1f0);self.app.write_bytes(raw)
        self.assertEqual(b.read_app(self.app),(raw,b.VERSION))
        self.assertGreater(b.APP_SLOT_SIZE-len(raw),0)
        self.assertIn('0x26f1f0/0x300000',self.log.getvalue())

    def test_stale_config_and_cache_reconfigured(self):
        self.graph('1.12.0-r45a2','1.12.0-r45a2')
        with patch.object(b,'run',side_effect=lambda *a,**k:self.graph()) as run:
            b.configure(self.args)
            run.assert_called_once_with(*self.args,'reconfigure')
            self.assertTrue(b.graph_identity_ok())
            b.configure(self.args)
            self.assertEqual(run.call_count,1)
        self.assertEqual(self.keep.read_bytes(),b'keep this')

    def test_sdkconfig_only_identity_updated(self):
        config=self.root/'sdkconfig.amoled216'
        config.write_text('CONFIG_APP_PROJECT_VER_FROM_CONFIG=y\nCONFIG_APP_PROJECT_VER="wrong"\n'
                          'CONFIG_APP_EXCLUDE_PROJECT_VER_VAR=y\nCONFIG_APP_EXCLUDE_PROJECT_NAME_VAR=y\n'
                          'CONFIG_SPIRAM=y\nCONFIG_APP_ROLLBACK_ENABLE=y\n')
        b.enforce_descriptor_config()
        s=config.read_text()
        for flag in b.DESC_FLAGS:self.assertIn('# '+flag+' is not set',s)
        self.assertNotIn('CONFIG_APP_PROJECT_VER=',s)
        self.assertIn('CONFIG_SPIRAM=y\nCONFIG_APP_ROLLBACK_ENABLE=y\n',s)
        b.enforce_descriptor_config();self.assertEqual(config.read_text(),s)

    def test_peer_config_migrates_existing_cache(self):
        config=self.root/'sdkconfig.amoled216'
        config.write_text('# CONFIG_BT_NIMBLE_ROLE_CENTRAL is not set\n'
                          '# CONFIG_BT_NIMBLE_ROLE_OBSERVER is not set\n'
                          '# CONFIG_NIMBLE_ROLE_CENTRAL is not set\n'
                          'CONFIG_BT_NIMBLE_MAX_CONNECTIONS=1\nCONFIG_SPIRAM=y\n')
        b.enforce_peer_config()
        cfg=config.read_text()
        for name in ('CONFIG_BT_NIMBLE_ROLE_CENTRAL','CONFIG_BT_NIMBLE_ROLE_OBSERVER',
                     'CONFIG_BT_NIMBLE_GATT_CLIENT','CONFIG_NIMBLE_ROLE_CENTRAL'):
            self.assertIn(name+'=y',cfg)
        self.assertIn('CONFIG_BT_NIMBLE_MAX_CONNECTIONS=1\nCONFIG_SPIRAM=y',cfg)
        b.enforce_peer_config();self.assertEqual(cfg,config.read_text())

    def test_no_rebuild_when_descriptor_matches(self):
        self.graph()
        self.app.write_bytes(app_image(b.VERSION))
        with patch.object(b,'run') as run:
            _,ver=b.compile_app(self.args)
            run.assert_called_once_with('ninja','all',cwd=self.build)
        self.assertEqual(ver,b.VERSION);self.assertTrue(self.obj.exists())

    def test_descriptor_retry_recovers_without_cleaning(self):
        self.graph()
        calls=[]
        def run(*args,**kwargs):
            calls.append(args)
            if args[-1]=='reconfigure':
                self.graph()
            elif len(calls)==1:
                self.app.write_bytes(app_image('1.12.0-r45a2'))
            else:
                self.assertFalse(self.obj.exists())
                self.app.write_bytes(app_image(b.VERSION))
        with patch.object(b,'run',side_effect=run):
            self.assertEqual(b.compile_app(self.args)[1],b.VERSION)
        self.assertEqual(calls,[('ninja','all'),tuple(self.args+['reconfigure']),('ninja','all')])
        self.assertEqual(self.keep.read_bytes(),b'keep this')

    def test_retry_bounded_and_wrong_version_rejected(self):
        self.graph()
        self.app.write_bytes(app_image('1'))
        with patch.object(b,'run') as run:
            with self.assertRaisesRegex(RuntimeError,"found '1', expected"):
                b.compile_app(self.args)
        self.assertEqual(run.call_count,3);self.assertTrue(self.keep.exists())

    def test_reject_wrong_project_and_damaged_image(self):
        self.app.write_bytes(app_image(b.VERSION,'tamanest_lcd154'))
        with self.assertRaisesRegex(RuntimeError,'Wrong application project'):b.read_app(self.app)
        raw=bytearray(app_image(b.VERSION));raw[303]^=1;self.app.write_bytes(raw)
        with self.assertRaisesRegex(RuntimeError,'checksum'):b.read_app(self.app)

    def test_reject_oversized_image_without_retry(self):
        self.app.write_bytes(app_image(b.VERSION,size=0x300010))
        with patch.object(b,'run') as run:
            with self.assertRaisesRegex(RuntimeError,'exceeds 3 MiB'):b.compile_app(self.args)
            run.assert_called_once()

    def test_updater_requires_exact_validated_image(self):
        raw=app_image(b.VERSION);self.app.write_bytes(raw)
        part=self.build/'partition_table'/'partition-table.bin';part.parent.mkdir()
        part.write_bytes(partition_table(0x300000))
        receipt=self.build/'validated_app.json'
        receipt.write_text(json.dumps({'project':b.PROJECT,'version':b.VERSION,
                                       'sha256':u.digest(raw),'bytes':len(raw)}))
        self.assertEqual(u.load_build(),raw)
        self.app.write_bytes(app_image('1.12.0-r45a2'))
        with self.assertRaisesRegex(RuntimeError,'Wrong firmware version'):u.load_build()
        self.app.write_bytes(raw);receipt.unlink()
        with self.assertRaisesRegex(RuntimeError,'No validated successful build'):u.load_build()

if __name__=='__main__':unittest.main(verbosity=2)
