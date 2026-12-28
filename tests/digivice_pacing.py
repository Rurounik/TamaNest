# SPDX-License-Identifier: GPL-3.0-or-later
"""Build the host probe with a synchronous memory sink. Requires GCC and G++.

python3 tests/digivice_pacing.py amoled game.bin own.dv.sav 1200 smooth 10:1
python3 tests/digivice_pacing.py lcd game.bin own.dv.sav 900 native walk

Uses the panel test's bus stand-in and the firmware's conversion functions.
The host neither simulates ESP32-S3 speed nor delays SPI or storage reads.
"""

import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def routine(source, start):
    i = source.index(start)
    return source[i:source.index("\n}", i) + 2] + "\n"


def driver(lcd):
    fixture = (ROOT / "tests/digivice_panel.c").read_text()
    stop = '#include "digivice_panel.inc"'
    fixture = fixture[:fixture.index(stop) + len(stop)] + "\n"
    if not lcd:
        # Reuse the firmware definitions so this benchmark follows changes
        # to the 3x Matrix path. The regular regression fixture uses dummy LUTs.
        source = (ROOT / "main/main.c").read_text()
        game = (ROOT / "main/dmc_session.inc").read_text()
        funcs = ["static uint16_t dc_rgb(", "static inline uint16_t dc_tint(",
                 "static inline uint16_t dc_dim(", "typedef struct { uint16_t a,b,c,d; } DcCell;"]
        colors = ("static const int dc_strength=1;\n" +
                  routine(source, "static const uint8_t r02_half_1[64] =") +
                  "".join(routine(game, f) for f in funcs))
        fixture = (fixture[:fixture.index("typedef struct { uint16_t a,b,c,d; } DcCell;")] +
                   colors + fixture[fixture.index("static void send_rect("):])
        fixture = fixture.replace(routine(fixture, "static void dc_expand("),
                                  routine(game, "static inline void dc_emit_pair(") +
                                  routine(game, "static void dc_expand("))
    return fixture + PRESENT


PRESENT = r"""
void present(const uint16_t *img,const DvBounds *bounds,DvTween *pose,int first){
    static uint16_t last[128*128];
    dc_zoom=3;dc_lcd=0;dc_sat=100;
#if CONFIG_TAMANEST_BOARD_LCD154
    dc_effect=FX_OFF;
#else
    static DvPalette cache;dv_palette=&cache;
    dc_effect=FX_MATRIX;dv_ark_panel=true;
#endif
    DvBands bands;DcRegion a[8],rects[8];
    int n=dv_capture(last,img,&bands,first?NULL:bounds);
    int m=dv_group_ark(&bands,n,a);
    if(first){a[0]=(DcRegion){0,0,128,128};m=1;}
    if(m){
        DcRegion *list=a;
        if(pose && pose->count && !first){
            if(pose->selector) {memcpy(pose->end,last,sizeof pose->end);dv_project_rows(pose);}
            m=dv_windows(rects,pose,NULL,a,m);
            list=rects;
            int area=0;
            for(int i=0;i<m;i++)area+=dc_area(list[i]);
            if(area<=128*64) {
                assert(dv_send_pose(pose,1,list,m));
                assert(dv_send_pose(pose,2,list,m));
            }
        }
        const ColourFrame cf={last,128,128,128};
        assert(dv_flush(&cf,list,m));
#if !CONFIG_TAMANEST_BOARD_LCD154
        assert(!queued);
#endif
    }
    assert(!memcmp(img,last,32768));
}
"""


def main():
    if len(sys.argv) < 6 or sys.argv[1] not in ("amoled", "lcd"):
        sys.exit(__doc__)
    lcd = int(sys.argv[1] == "lcd")
    with tempfile.TemporaryDirectory() as td:
        dest = Path(td)
        bridge = dest / "sink.c"
        bridge.write_text(driver(lcd))
        flags = ["-O2", "-Imain", "-Icomponents/dmc", "-Icomponents/dmc/compat",
                 f"-DCONFIG_TAMANEST_BOARD_LCD154={lcd}"]
        obj = dest / "sink.o"
        exe = dest / "dvpace"
        subprocess.run(["gcc", "-std=gnu17", *flags, "-c", bridge, "-o", obj],
                       cwd=ROOT, check=True)
        subprocess.run(["g++", "-std=c++20", "-pthread", *flags, "-DTEST_PANEL",
                        "tests/digivice_pacing.cpp", "components/dmc/digivice.cpp",
                        "components/dmc/isa/unsp_amalgam.cpp", obj, "-o", exe],
                       cwd=ROOT, check=True)
        subprocess.run([exe, *sys.argv[2:]], check=True)


if __name__ == "__main__":
    main()
