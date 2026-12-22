"""Run the production DMC core with personal dumps. No binaries are bundled."""
from pathlib import Path
import argparse
import os
import subprocess as sp
from tempfile import TemporaryDirectory

root = Path(__file__).resolve().parents[1]
comp = root/'components/dmc'
tests = root/'tests'
parser = argparse.ArgumentParser()
parser.add_argument('bios', type=Path)
parser.add_argument('roms', type=Path, help='Directory containing DMC or PenC dumps')
parser.add_argument('--captures', type=Path, help='Optional native RGB screenshots in PPM format')
parser.add_argument('--sanitize', action='store_true')
parser.add_argument('--penc',action='store_true',help='Use 231024A and PenC cartridges')
parser.add_argument('--extra',type=Path,help='Additional directory for spi_cleaned_231107A dumps')
mode = parser.add_mutually_exclusive_group()
mode.add_argument('--clock', type=int, choices=range(1,25), metavar='HOURS',
                  help='Run the worker with an independent RTC and a simulated menu pause (1-24 hours)')
mode.add_argument('--day',type=int,choices=range(24),metavar='HOUR',
                    help='Compare 24 h of continuous play and light sleep from hour 0-23')
args = parser.parse_args()
dirs = [args.roms] + ([args.extra] if args.extra else [])
prefixes = ('penc_', 'spi_cleaned_231107a_') if args.penc else ('dmc_',)
images = sorted(p.resolve() for d in dirs for p in d.iterdir()
                if p.suffix.lower()=='.bin' and p.name.lower().startswith(prefixes))
if not images:
    parser.error('No matching images in the selected directory')
bios = args.bios.resolve(strict=True)
flags = ['-O2','-Wall','-Wextra','-Werror','-DESP_PLATFORM','-DDMC_TEST','-I',comp,'-I',comp/'compat']
if args.sanitize:
    flags += ['-O1','-g','-fsanitize=address,undefined','-fno-sanitize-recover=all',
              '-fno-omit-frame-pointer','-no-pie']
cpp = ['g++','-std=c++20','-fno-exceptions','-fno-rtti',*flags,'-Wno-unused-parameter',
       '-Wno-unused-variable','-Wno-unused-but-set-variable','-Wno-sign-compare']
with TemporaryDirectory() as folder:
    tmp = Path(folder)
    def run(*cmd, env=None, timeout=120):
        sp.run(list(map(str,cmd)),check=True,env=env,cwd=tmp,timeout=timeout)
    objs = []
    for path in ['dmc.cpp','gpce4.cpp','st7735.cpp','isa/unsp_amalgam.cpp']:
        obj = tmp/(Path(path).stem+'.o')
        run(*cpp,'-c',comp/path,'-o',obj)
        objs.append(obj)
    if args.day is not None:
        run(*cpp,'-Wno-subobject-linkage',*objs[1:],tests/'dmc_day.cpp','-o',tmp/'day')
        for image in images:
            run(tmp/'day',bios,image,args.day,timeout=1200)
        raise SystemExit(0)
    if args.clock is None and args.penc:
        run(*cpp,'-Wno-subobject-linkage',*objs[1:],tests/'penc_test.cpp','-o',tmp/'core')
    elif args.clock is None:
        run(*cpp, *objs, tests/'dmc_test.cpp','-o',tmp/'core')
    # Compile the launcher's real identification, grouping and disk cache.
    src = (root/'main/main.c').read_text()
    def section(a,b):
        start = src.index(a)
        return src[start:src.index(b,start)]
    launcher = section('static void str_lower(', '/* Plus Color family =') + \
               section('static RomModel rom_base(', '/* ----') + \
               section('static uint32_t rs_fnv(const uint8_t *p, size_t n)\n{','static bool rs_open(') + \
               section('static const char *rom_folder_of(const char *file)\n{','static int rom_loose_count(')
    (tmp/'launcher_test.inc').write_text(launcher.replace('/sdcard/saves/rom_index.bin','rom_index.bin'))
    # Use the firmware's real LCD masks, preference logic, menu selector
    # and piezo synthesis branch. Only GPIO, NVS, speaker and LCD are stubs.
    controls = (section('static const uint8_t r02_half_1', '#if CONFIG_TAMANEST_BOARD_LCD154') +
                section('static char s_audio_file[64]', 'static void shell_load(') +
                section('static const char *const AUDIO_NAME[AU_PIEZO', 'static void flip_toggle(') +
                section('static float piezo_db(', 'static void audio_task('))
    controls += """static void render_tone(unsigned voice, int16_t *pcm) {
        const int s_sound=50;
        const bool audio_hold=false, mix_audio=false;
        static uint32_t phase;
        static DmcPiezo dc_osc;
        uint32_t inc=0;
        bool loud=false;
    """ + section('const bool fast_audio = mix_audio', 'const uint32_t lat_ms') + \
        section('static uint32_t pz_hz,', '#if TN_OUR_CLASSICS') + \
        'for(int i=0;i<256;i++){\n' + section('if (s_dmc_active && s_audio_mode == AU_PIEZO)', '#if TN_OUR_CLASSICS') + \
        section('if(s_dmc_active && penc_mix(&s_penc_fx,pcm,AUDIO_CHUNK,s_sound))loud=true;', 'aclk += adv;').replace('AUDIO_CHUNK','256') + \
        'if(voice)assert(loud);\n}\n'
    (tmp/'controls_test.inc').write_text(controls)
    # Keep the production input loop, palette, display strips and slider.
    # The simulated device uses no LVGL and needs only the direct branch.
    menu = (section('static int vlcd_text_small(int x,', 'static void vlcd_text_small_center(') +
            section('static void vlcd_panel_present(const uint16_t *pal, const uint16_t *grid)\n{',
                    'static void panel_fill_black(') +
            section('static void vlcd_present(void)\n{','#if TL_MENUSHOT') +
            '    vlcd_panel_present(pal,grid);\n}\n' +
            section('static int level_edit_preview(', 'static int level_edit(') +
            section('static void sat_slider_draw(', 'static void saturation_edit('))
    (tmp/'menu_test.inc').write_text(menu)
    panel = (section('static inline uint16_t gap_col(uint16_t c)\n{', 'static void bezel_draw(') +
             section('static bool shot_save(char *name, size_t n)\n{', 'static void dev_skin_job('))
    (tmp/'panel_test.inc').write_text(panel.replace('/sdcard/screenshots', 'screenshots'))
    if args.clock is not None:
        run('gcc','-std=gnu11',*flags,'-I',tmp,'-pthread','-c',tests/'dmc_clock_test.c','-o',tmp/'rtc.o')
        run(*cpp,'-DDMC_CLOCK_TEST','-Wno-subobject-linkage',*objs[1:],tests/'dmc_day.cpp',
            tmp/'rtc.o','-pthread','-lm','-o',tmp/'rtc')
        for image in images:
            for scenario in ('base','menu','ahead','behind','off'):
                run(tmp/'rtc',bios,image,8,args.clock,scenario,timeout=1200)
        raise SystemExit(0)
    run(*cpp,'-Wno-subobject-linkage',*objs[1:],tests/'dmc_blocks.cpp','-o',tmp/'blocks')
    run('gcc','-std=gnu11',*flags,'-I',tmp,'-pthread','-c',tests/'dmc_ui.c','-o',tmp/'ui.o')
    run(*cpp, *objs,tmp/'ui.o','-pthread','-lm','-o',tmp/'ui')
    for image in images:
        env = os.environ.copy()
        if args.captures:
            out = args.captures.resolve()/image.stem
            out.mkdir(parents=True,exist_ok=True)
            env['DMC_CAPTURES'] = str(out)
        run(tmp/'core',bios,image,env=env)
        run(tmp/'blocks',bios,image)
    run(tmp/'ui',bios,*images,timeout=90)
