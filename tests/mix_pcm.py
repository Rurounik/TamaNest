"""Render the production audio loop into a counting sink on Linux."""
from pathlib import Path
import subprocess
import sys
import tempfile
import mix_local as ml

def prepare_pcm(d, duration=114000):
    s=ml.src
    def part(a,b):
        start=s.index(a)
        return s[start:s.index(b,start)]
    # Keep the queue, playback clock and actual speaker synthesis.
    # Skip platform setup, task notifications and unrelated menu sounds.
    (d/'dmc.h').write_bytes((ml.root/'components/dmc/dmc.h').read_bytes())
    (d/'pix_machine.h').write_bytes((ml.root/'components/pix/core/pix_machine.h').read_bytes())
    code='#include "pix_pcm.h"\n#include "penc_feedback.h"\nstatic PencFeedback s_penc_fx;\n'
    code+='#include "dmc_piezo.h"\nstatic const bool s_dmc_active = false;\n'
    code+=part('#define AUDIO_RATE ', 'static volatile uint64_t s_pub_cycles')
    code+=part('#define AUDIO_OFF_AFTER_MS ', 'static int64_t s_audio_on_at')
    code+=part('#define BUZZER_AMPLITUDE ', '\n')+'\n'
    code+=part('static uint32_t s_tone_changes;', 'static void tone_reset(')
    code+=part('static float piezo_db(', '    static s56_osc s56_dac;')
    code+='    for (int ms=0; ms<%d; ms=guest_ms) {\n' % duration
    code+=part('        uint64_t emu = read_cycles();','            /* S56_PIEZO.')
    code+=part('            if (s_dmc_active && s_audio_mode == AU_PIEZO)', '    }\n}\n\n/* ----')
    code+='    }\n    free(pcm);\n}\n'
    (d/'pcm.inc').write_text(code)

def launch():
    with tempfile.TemporaryDirectory() as tmp:
        d=Path(tmp)
        prepare_pcm(d)
        test=ml.build(d,'mix_pcm.c',libs=['-lm'])
        for name in sys.argv[1:]:
            print(Path(name).name,flush=True)
            checks=[]
            for trial in ([],["1"],["2"]):
                out=subprocess.check_output([test,Path(name).resolve(),*trial],cwd=d,timeout=150,text=True)
                print(out,end='',flush=True)
                checks.extend(line for line in out.splitlines() if line.startswith('cue '))
            assert len(checks)==2 and checks[0]==checks[1],checks

if __name__=='__main__':
    launch()
