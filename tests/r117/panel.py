#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Exercise production window selection, scaling and AMOLED DMA ownership on the host."""
from pathlib import Path
import subprocess
import tempfile

def section(text,start,stop):
    i=text.index(start)
    return text[i:text.index(stop,i+len(start))]

dmc=Path('main/dmc_session.inc').read_text()
ui=Path('main/main.c').read_text()
board=Path('bsp/esp32_s3_touch_amoled_2_16/esp32_s3_touch_amoled_2_16.c').read_text()
sources=[
    section(board,'esp_err_t bsp_amoled_blit_sync(', 'esp_err_t bsp_display_new('),
    section(ui,'static const uint8_t r02_half_1[64] = {','#if CONFIG_TAMANEST_BOARD_LCD154'),
    section(dmc,'static int dc_zoom,','static void dc_radio_memory'),
    section(dmc,'static uint16_t dc_rgb(', 'static void dc_display_load('),
    section(dmc,'static inline uint16_t dc_dim(', 'static uint16_t dc_shell_px('),
    section(dmc,'_Static_assert(sizeof(DcDamage)', '/* Paused menu previews')
]
with tempfile.TemporaryDirectory() as directory:
    root=Path(directory)
    (root/'render.inc').write_text('\n'.join(sources))
    for lcd in (0,1):
        subprocess.run(['cc','-std=gnu17','-O2','-Wall','-Werror','-Wno-unused-function',
                        '-DCONFIG_TAMANEST_BOARD_LCD154='+str(lcd),'-Imain','-Icomponents/dmc',
                        '-I'+directory,'tests/r117/panel.c','-o',str(root/'panel')],check=True)
        subprocess.run([str(root/'panel')],check=True)
