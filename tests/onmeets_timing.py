"""Host checks independent of ROM data. Run from the project root."""
from pathlib import Path
from tempfile import TemporaryDirectory
import subprocess
import mix_local as ml
from mix_pcm import prepare_pcm

def run(d):
    start=ml.src.index('static volatile uint8_t s_btn_mask = 0;')
    end=ml.src.index('static esp_partition_mmap_handle_t s_mmap_handle',start)
    (d/'keys.inc').write_text(ml.src[start:end].replace('__asm__ volatile("memw")',
        '__atomic_thread_fence(__ATOMIC_RELEASE)'))
    exe=d/'gate'
    subprocess.run(['gcc','-std=gnu11','-O2','-I',d,'-I',ml.root/'main',
        '-I',ml.root/'components/tama_core',ml.root/'tests/wg_gate.c','-o',exe],check=True)
    subprocess.run([exe],cwd=d,check=True,timeout=15)
    code=ml.block('bool t18_peer_dma_ready(void)')
    code+=ml.block('static void t18_peer_strip(bool loan)')
    code+=ml.block('bool t18_bt_shrink_memory(size_t peer_need)')
    code+=ml.block('void t18_bt_unshrink_memory(void)')
    code+=ml.block('static void audio_mode_load(const char *filename)\n{')
    code+=ml.block('static void audio_pick(void)\n{')
    (d/'resources.inc').write_text(code)
    (d/'display.inc').write_text(ml.block('        if (s_present_on && peer_strip_request!=peer_strip_released)', '\n        }'))
    exe=d/'resources'
    subprocess.run(['gcc','-std=gnu11','-O2','-I',d,'-I',ml.root/'main',
        ml.root/'tests/onmeets_resources.c','-lm','-o',exe],check=True)
    subprocess.run([exe],cwd=d,check=True,timeout=15)
    prepare_pcm(d,3000)
    (d/'esp_heap_caps.h').write_text('#define heap_caps_malloc(n,c) malloc(n)\n')
    exe=d/'audio'
    subprocess.run(['gcc','-std=gnu11','-O2','-I',d,'-I',ml.root/'main',
        ml.root/'tests/onmeets_audio.c','-lm','-o',exe],check=True)
    for profile in ('0','1','2'):
        subprocess.run([exe,profile],cwd=d,check=True,timeout=15)

if __name__=='__main__':
    with TemporaryDirectory() as folder:
        run(Path(folder))
