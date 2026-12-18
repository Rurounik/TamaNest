"""Build real tn4u_ble.c with mocked SDK APIs; requires GCC and 3 original ROM paths."""
import subprocess, tempfile, sys
from pathlib import Path
assert len(sys.argv)==4, 'usage: python tests/run_4u_r45_heap.py <4u-jp> <4u-English> <4u-plus>'
p=Path(__file__).resolve().parents[1]; d=p/'components/tama_core'; t=d/'tn4u'
with tempfile.TemporaryDirectory() as tmp:
 q=Path(tmp);src=(p/'main/tn4u_ble.c').read_text()
 for line in src.splitlines():
  if line.startswith('#include "'):
   name=line.split('"')[1]
   if name.startswith(('esp_', 'host/', 'freertos/', 'nimble/', 'services/')):
    f=q/name;f.parent.mkdir(parents=True,exist_ok=True);f.write_text('// SDK API stub supplied by test_4u_r45_heap.c\n')
 (q/'tc.h').write_text('''#pragma once
#include <stdint.h>
#include <stdbool.h>
typedef struct {uint8_t a0ram[0x9000];struct{bool disp_on,sleep_out;}lcd;bool halted,stopped,flash_busy,flash_autoselect;uint32_t pc,sp,pending_irq;uint64_t cycles;} Emu;
static inline void put_le32(uint8_t*p,uint32_t x){for(unsigned i=0;i<4;i++)p[i]=(uint8_t)(x>>(8*i));}
static inline uint32_t mem_read32(Emu*e,uint32_t a){uint8_t*p=e->a0ram+a;return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
''')
 cmd=['gcc','-std=c11','-O2','-Wall','-Wextra','-Wno-unused-variable','-Wno-unused-parameter','-Werror=implicit-function-declaration','-I',str(q),'-I',str(d),'-I',str(t),'-I',str(p/'main'),str(p/'tests/test_4u_r45_heap.c')]+[str(t/n) for n in ['tn4u.c','tn4u_idle.c','tn4u_profile.c','tn4u_radio.c','tn4u_peer.c']]+['-o',str(q/'test')]
 subprocess.run(cmd,check=True);subprocess.run([str(q/'test')]+sys.argv[1:],check=True)
