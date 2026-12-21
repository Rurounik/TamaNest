"""Optional R22 regression with personal, uncompressed Fantasy English and Wonder Garden images."""
from pathlib import Path
import subprocess
import sys
import tempfile
import hashlib
import mix_local as ml
from mix_pcm import prepare_pcm

flags='LINK IDLE_MEMO HLE_FILL HLE_COUNT HLE_K2VIS FAST_LOOP CPU_SLOW=4 RAW_LABEL THUMB_FAST ARM_FAST PRES_PARA LEAF MEMO RADIO'

def check_rom(path):
    if hashlib.sha256(path.read_bytes()).hexdigest() not in (
        'c4748cced46ab794162084787fdca44e21e7259c66cfa0123c75e593397f721d',
        '546ddceb215eb70ffc983abb73a8ee5c7f4912671b5761963f7df6f5ba6aa7d5'):
        sys.exit('Different image. Timed input only matches the tested editions.')
    return path

def prepare(d):
    s=ml.src
    def part(start,end):
        i=s.index(start)
        return s[i:s.index(end,i)]
    prepare_pcm(d,200100)
    code=part("enum { EG_IDLE,", "#define T18_NAP_MS")
    code+=ml.block("static void pts_job(void *a)")
    code+=ml.block("static void full_care_t18(void *a)")
    code+=ml.block("static bool t18_job_ok;")
    (d/'tools.inc').write_text(code)
    step=part('                /* React to the edge actually consumed','                {   static int rm =')
    step+=part('                t18g_run_us(us, gmask);','                if (dg_last - s0_ > dg_step)')
    step+=part('                gns += us * 1000ULL; owed -= (int64_t)us * 1000;\n                s_t18rec_gns', '                if ((r02_publish||wake)')
    (d/'step.inc').write_text(step)
    (d/'limits.inc').write_text(ml.block('#define FAST_FILL_Q ', '\n') + ml.block('#define SAVE_FP_Q ', '\n'))
    (d/'esp_heap_caps.h').write_text('#define heap_caps_malloc(n,c) malloc(n)\n#define heap_caps_calloc(n,s,c) calloc(n,s)\n')
    (d/'esp_log.h').write_text(''.join('#define ESP_LOG'+level+'(...)\n' for level in 'IWED'))

def build(d):
    prepare(d)
    core=ml.root/'components/t18_core'
    exe=d/'onmeets'
    subprocess.run(['gcc','-std=gnu11','-O3','-include','stdio.h','-Werror=implicit-function-declaration',
                    *['-DT18_'+f for f in flags.split()],'-I',core,'-I',ml.root/'main','-I',d,
                    ml.root/'tests/onmeets_local.c',core/'t18cpu.c','-lm','-o',exe],check=True)
    return exe

if __name__=='__main__':
    if len(sys.argv)<2:
        sys.exit("Pass one or both personal images as arguments.")
    with tempfile.TemporaryDirectory() as folder:
        d=Path(folder)
        exe=build(d)
        for arg in sys.argv[1:]:
            rom=Path(arg).resolve()
            check_rom(rom)
            print(rom.name,flush=True)
            for state in ('base','fast'):
                subprocess.run([exe,rom,state],cwd=d,check=True,timeout=180)
