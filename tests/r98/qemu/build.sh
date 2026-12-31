#!/bin/bash
set -eu
cd tests/r98/qemu
grep -E '^(# )?CONFIG_(ESP_SYSTEM_MEMPROT|SPIRAM|FREERTOS_HZ=|ESP_DEFAULT_CPU_FREQ_MHZ_|COMPILER_OPTIMIZATION_SIZE=)' ../../../sdkconfig.defaults > selected
cat >>selected <<'CFG'
CONFIG_ESPTOOLPY_FLASHSIZE_16MB=y
CONFIG_PARTITION_TABLE_CUSTOM=y
CONFIG_PARTITION_TABLE_CUSTOM_FILENAME="partitions.csv"
CONFIG_ESP_MAIN_TASK_STACK_SIZE=16384
CONFIG_ESP_CONSOLE_UART_DEFAULT=y
CONFIG_LOG_DEFAULT_LEVEL_WARN=y
CONFIG_FREERTOS_WATCHPOINT_END_OF_STACK=y
# CONFIG_ESP_TASK_WDT_EN is not set
CFG
idf.py -DSDKCONFIG_DEFAULTS=selected build >build.log 2>&1 || {
  grep -E 'error:|CMake Error|FAILED:|undefined reference' build.log | head -35
  tail -30 build.log
  exit 1
}
cd build
python3 - <<'PY'
from pathlib import Path
import json
image = bytearray(b'\xff'*0x1000000)
for ptr, name in json.loads(Path('flasher_args.json').read_text())['flash_files'].items():
    buf = Path(name).read_bytes()
    i = int(ptr,0)
    assert i+len(buf) <= 0x400000
    image[i:i+len(buf)] = buf
Path('../empty.img').write_bytes(image)
PY
