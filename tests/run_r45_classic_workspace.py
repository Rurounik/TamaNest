"""GCC regression of the exact R45 V3/Ura state allocation path.
Usage: python tests/run_r45_classic_workspace.py V3.bin URA.bin [R44-folder]
Optional baseline R44-folder is the extracted R44 cumulative package.
"""
import subprocess, sys, tempfile
from pathlib import Path
p=Path(__file__).resolve().parents[1]
assert len(sys.argv) in (3,4)
with tempfile.TemporaryDirectory() as tmp:
 q=Path(tmp)
 (q/'esp_attr.h').write_text('#define EXT_RAM_BSS_ATTR __attribute__((section(".ext_bss")))\n')
 (q/'esp_heap_caps.h').write_text('#include <stddef.h>\n#define MALLOC_CAP_INTERNAL 1\n#define MALLOC_CAP_8BIT 2\nvoid *heap_caps_malloc(size_t,unsigned);\nvoid heap_caps_free(void*);\n')
 def run(root,baseline):
  d=root/('main/our_classics/classic_6502' if not baseline else '.vintage-port/our_classics/classic_6502')
  out=q/('baseline' if baseline else 'current')
  args=['gcc','-O2','-std=c11','-I',str(q),'-I',str(d)]
  args+=['-DR44_BASELINE'] if baseline else ['-DESP_PLATFORM']
  args += [str(p/'tests/test_r45_classic_workspace.c'),str(d/'vintage_v3cpu.c'),str(d/'vintage_uracpu.c'),'-o',str(out)]
  subprocess.run(args,check=True)
  return subprocess.check_output([str(out)]+sys.argv[1:3],text=True)
 result=run(p,False);print(result,end='')
 if len(sys.argv)==4:
  baseline=run(Path(sys.argv[3]),True)
  assert result.splitlines()[:4]==baseline.splitlines(),(result,baseline)
  print("PASS byte-level state fingerprint parity with R44 on both real ROMs, internal and PSRAM fallback")
