#!/bin/bash
set -eu
cd tests/r85/qemu
# Keep the TLS, RAM, CPU, transport and tick choices from the actual firmware.
grep -E '^(# )?CONFIG_(MBEDTLS_|WS_|SPIRAM|FREERTOS_HZ=|ESP_DEFAULT_CPU_FREQ_MHZ_|COMPILER_OPTIMIZATION_SIZE=|LWIP_TCP_SND_BUF_DEFAULT=)' \
    ../../../sdkconfig.defaults > selected
if [ "$CROSS" = off ]; then
    sed -i '/CROSS_SIGNED_VERIFY/d' selected
fi
# GDMA reads of PSRAM by the S3 hash peripheral fail in this QEMU build.
# Isolate the peripheral without relaxing certificate or name validation.
sed -i '/CONFIG_MBEDTLS_HARDWARE_SHA/d' selected
cat >>selected <<'CFG'
# CONFIG_MBEDTLS_HARDWARE_SHA is not set
CONFIG_ESPTOOLPY_FLASHSIZE_4MB=y
CONFIG_ETH_USE_OPENETH=y
CONFIG_ESP_MAIN_TASK_STACK_SIZE=8192
CONFIG_ESP_CONSOLE_UART_DEFAULT=y
CONFIG_LOG_DEFAULT_LEVEL_WARN=y
CONFIG_FREERTOS_WATCHPOINT_END_OF_STACK=y
CFG
idf.py -DSDKCONFIG_DEFAULTS=selected build >build.log 2>&1 || {
    grep -E 'error:|CMake Error|FAILED:|undefined reference' build.log | head -30
    tail -35 build.log
    exit 1
}
grep -E 'CONFIG_MBEDTLS_(CERTIFICATE_BUNDLE|EXTERNAL_MEM_ALLOC|HARDWARE_SHA)|CONFIG_SPIRAM_MODE_OCT|CONFIG_ETH_USE_OPENETH' sdkconfig
if [ "$CROSS" = on ]; then
    grep -qx 'CONFIG_MBEDTLS_CERTIFICATE_BUNDLE_CROSS_SIGNED_VERIFY=y' sdkconfig
else
    ! grep -qx 'CONFIG_MBEDTLS_CERTIFICATE_BUNDLE_CROSS_SIGNED_VERIFY=y' sdkconfig
fi
grep -qx 'CONFIG_MBEDTLS_CERTIFICATE_BUNDLE_DEFAULT_CMN=y' sdkconfig
grep -qx 'CONFIG_MBEDTLS_EXTERNAL_MEM_ALLOC=y' sdkconfig
grep -qx '# CONFIG_MBEDTLS_HARDWARE_SHA is not set' sdkconfig
cd build
python3 - <<'PY'
from pathlib import Path
import json
image=bytearray(b'\xff'*0x400000)
for ptr,name in json.loads(Path('flasher_args.json').read_text())['flash_files'].items():
    buf=Path(name).read_bytes()
    i=int(ptr,0)
    image[i:i+len(buf)]=buf
Path('../../flash.bin').write_bytes(image)
PY
