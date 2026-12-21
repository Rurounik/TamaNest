"""R22. Replay the game display against a simulated internal-RAM-only panel.
Run with no arguments for synthetic tests, or add your Wonder Garden image.
The ROM and all private save/frame captures stay in local temporary storage.
"""
from pathlib import Path
from tempfile import TemporaryDirectory
import argparse, hashlib, os, subprocess as sp

ROOT=Path(__file__).resolve().parents[1]

def extract():
    s=(ROOT/'main/main.c').read_text()
    transport=s+(ROOT/'main/wg_panel.c').read_text()+(ROOT/'main/CMakeLists.txt').read_text()
    for old in ('--wrap=spi_device_', '__wrap_spi_device_', 'wg_panel_push(', 'SPI_TRANS_DMA_USE_PSRAM'):
        assert old not in transport,old
    def part(a,b):
        i=s.index(a)
        return s[i:s.index(b,i)]
    # Keep the actual AMOLED init, sleep, wake, diff, filters, send and fence.
    # Omit only unrelated classic shading and the LCD154 scaling loop.
    state=part('static WgDisplay wg_disp;', '/* 2.16: the picture')+'\n#endif\n'
    init=part('static void game_display_begin(void)\n{','static void game_display_end(void)')
    tables=part('static void size_tables(void)','static bool s_shell_on')
    masks=part('static const uint8_t r02_half_1', '#if CONFIG_TAMANEST_BOARD_LCD154')
    frame=part('static void game_present(void)\n{','static void screen_fill(')
    start=frame.index('            if (filter4x) {')
    end=frame.index('            if (filter_n) {',start)
    return state+init+tables+masks+frame[:start]+frame[end:]

def capture(tmp,rom):
    import onmeets_local as local
    if hashlib.sha256(rom.read_bytes()).hexdigest()!='546ddceb215eb70ffc983abb73a8ee5c7f4912671b5761963f7df6f5ba6aa7d5':
        raise SystemExit('Use the verified Wonder Garden edition for the timed replay.')
    local.prepare(tmp)
    exe=tmp/'boot'
    core=ROOT/'components/t18_core'
    sp.run(['gcc','-std=gnu11','-O3','-include','stdio.h','-Werror=implicit-function-declaration',
            *['-DT18_'+f for f in local.flags.split()],'-I',core,'-I',ROOT/'main',
            '-I',ROOT/'tests','-I',tmp,ROOT/'tests/wg_boot.c',core/'t18cpu.c',
            '-lm','-o',exe],check=True)
    sp.run([exe,rom,'seed','0','unused'],cwd=tmp,check=True,timeout=240,stdout=sp.DEVNULL)
    paths=[]
    for save in ('fresh','check.sav','child.sav','teen.sav'):
        for fast in ('0','1'):
            frame=tmp/(save+fast+'.frame')
            sp.run([exe,rom,save,fast,frame],cwd=tmp,check=True,timeout=120)
            assert frame.stat().st_size==32768
            paths.append(frame)
    return paths

def test(rom=None):
    with TemporaryDirectory() as d:
        tmp=Path(d)
        (tmp/'render.inc').write_text(extract())
        exe=tmp/'panel'
        sp.run([os.getenv('CC','gcc'),'-O2','-std=gnu11','-Wall','-Werror',
                '-I',tmp,'-I',ROOT/'main',ROOT/'tests/wg_panel_test.c',
                ROOT/'main/wg_panel.c','-o',exe],check=True)
        frames=capture(tmp,rom) if rom else []
        sp.run([exe,*frames],cwd=tmp,check=True)

if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('image',nargs='?',type=Path)
    args=p.parse_args()
    test(args.image.resolve() if args.image else None)
