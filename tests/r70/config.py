# SPDX-License-Identifier: GPL-3.0-or-later
"""Upgrade the two generated R69 configs in a temporary directory."""
from pathlib import Path
from tempfile import TemporaryDirectory
import sys
sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[2]/'amoled216'))
from tamanest import migrate_log_default, migrate_r83, migrate_r85, migrate_room_sha, migrate_r109, migrate_r111
assert 'Rurounik R115' in (Path(__file__).resolve().parents[2]/'amoled216/iniciar.cmd').read_text()
with TemporaryDirectory() as temp:
    for board, nl in [('CONFIG_TAMANEST_BOARD_LCD154=y','\r\n'),('CONFIG_TAMANEST_BOARD_AMOLED216=y','\n')]:
        p=Path(temp)/'sdkconfig'
        p.unlink(missing_ok=True)
        migrate_log_default(p)
        assert not p.exists()
        data=nl.join([board,'CONFIG_LOG_DEFAULT_LEVEL_INFO=y',
                      '# CONFIG_LOG_DEFAULT_LEVEL_WARN is not set','CONFIG_LOG_DEFAULT_LEVEL=3',
                      'CONFIG_LOG_MAXIMUM_EQUALS_DEFAULT=y','CONFIG_LOG_MAXIMUM_LEVEL=3',
                      'CONFIG_ESPTOOLPY_FLASHSIZE_16MB=y',''])
        p.write_bytes(data.encode())
        migrate_log_default(p)
        x=p.read_bytes()
        assert x==nl.join([board,'CONFIG_LOG_DEFAULT_LEVEL_WARN=y','CONFIG_LOG_MAXIMUM_EQUALS_DEFAULT=y',
                            'CONFIG_ESPTOOLPY_FLASHSIZE_16MB=y','']).encode()
        migrate_log_default(p)
        assert p.read_bytes()==x
        other=(board+nl+'CONFIG_LOG_DEFAULT_LEVEL_ERROR=y'+nl).encode()
        p.write_bytes(other)
        migrate_log_default(p)
        assert p.read_bytes()==other

        p.write_bytes(x + nl.join(['CONFIG_COMPILER_OPTIMIZATION_ASSERTIONS_ENABLE=y',
                                   'CONFIG_COMPILER_OPTIMIZATION_ASSERTION_LEVEL=2',
                                   'CONFIG_WS_BUFFER_SIZE=1024','']).encode())
        migrate_r83(p)
        after = p.read_bytes()
        assert b'CONFIG_COMPILER_OPTIMIZATION_ASSERTIONS_SILENT=y' in after
        assert b'ASSERTIONS_ENABLE=' not in after and b'CONFIG_WS_BUFFER_SIZE=4096' in after
        assert after.startswith(x)
        migrate_r83(p)
        assert p.read_bytes()==after

        key = b'CONFIG_MBEDTLS_CERTIFICATE_BUNDLE_CROSS_SIGNED_VERIFY'
        end = nl.encode()
        for stale in (b'', b'# ' + key + b' is not set' + end, key + b'=n' + end,
                      key + b'=y' + end + b'# ' + key + b' is not set' + end):
            p.write_bytes(after + stale)
            assert migrate_r85(p)
            assert p.read_bytes() == after + key + b'=y' + end
            assert not migrate_r85(p)
            assert p.read_bytes() == after + key + b'=y' + end
        sha = b'CONFIG_MBEDTLS_HARDWARE_SHA'
        off = b'# ' + sha + b' is not set'
        for old in (b'', sha + b'=y' + end, sha + b'=n' + end, off + end + sha + b'=y' + end):
            p.write_bytes(after + old)
            assert migrate_room_sha(p)
            assert p.read_bytes() == after + off + end
            assert not migrate_room_sha(p)
        cpu = b'CONFIG_PM_POWER_DOWN_CPU_IN_LIGHT_SLEEP'
        cache = b'CONFIG_PM_RESTORE_CACHE_TAGMEM_AFTER_LIGHT_SLEEP'
        for stale in (b'', b'# ' + cpu + b' is not set' + end, cpu + b'=n' + end, b'CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL=16384' + end,
                      cpu + b'=y' + end + cache + b'=y' + end + cpu + b'=n' + end):
            p.write_bytes(after + stale)
            assert migrate_r109(p)
            expected = end.join([cpu+b'=y', cache+b'=y',
                b'CONFIG_ESP_SLEEP_FLASH_LEAKAGE_WORKAROUND=y',
                b'CONFIG_ESP_SLEEP_PSRAM_LEAKAGE_WORKAROUND=y', b'CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL=1024', b''])
            assert p.read_bytes()==after+expected
            assert not migrate_r109(p) and p.read_bytes()==after+expected
        p.write_bytes(p.read_bytes()+b'CONFIG_ESP_ERR_TO_NAME_LOOKUP=y'+end)
        assert migrate_r111(p) and not migrate_r111(p)
        assert p.read_bytes()==after+expected+b'# CONFIG_ESP_ERR_TO_NAME_LOOKUP is not set'+end
        assert not migrate_r109(p)
        p.unlink()
        assert not migrate_r111(p)
        assert not migrate_r109(p) and not p.exists()
        assert not migrate_room_sha(p) and not p.exists()
        assert not migrate_r85(p) and not p.exists()
print('AMOLED/LCD sdkconfig upgrade and repeat builds OK')
