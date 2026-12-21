"""Check the firmware's button arbitration without ROMs or ESP-IDF."""
from pathlib import Path
import subprocess
import tempfile
import unittest


class DigimonKeys(unittest.TestCase):
    def test_chords(self):
        root = Path(__file__).resolve().parents[1]
        with tempfile.TemporaryDirectory() as tmp:
            exe = Path(tmp) / 'keys'
            subprocess.run(['gcc', '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror',
                            '-I', root / 'components/dmc', '-I', root / 'main',
                            '-x', 'c', '-', '-o', exe], input=r"""
#include <assert.h>
#include "dmc_keys.h"

static void shortcut(int first, int stagger, int duration, int release)
{
    DcChords c={0};
    DcHostKeys host={0};
    int requests=0;
    // Exactly one settings request. No accidental clock or back action.
    for(int t=0;t<=stagger+duration+50;t+=5){
        int raw=t<stagger ? first : t<stagger+duration ? 6 :
            t<stagger+duration+15 ? release : 0;
        int k=dc_chord_keys(&c,DMC_KEYS_IDLE,dc_game_keys(&host,raw,1000*t),1000*t);
        assert(!k || k==DMC_SETTINGS);
        requests+=k==DMC_SETTINGS;
        if(t>=stagger+35 || t>=stagger+duration)assert(requests==1);
    }
    assert(requests==1 && !host.held);
}

int main(void)
{
    const int keys[]={2,4};
    for(int i=0;i<2;i++)
        for(int gap=0;gap<=35;gap+=5)
            for(int ms=5;ms<=100;ms+=5)
                for(int release=0;release<=4;release+=2)
                    shortcut(keys[i],gap,ms,release);
    // ABC can begin with BC. A arrives last while the keys settle.
    for(int first=1;first<=6;first++){
        DcChords c={0};
        assert(!dc_chord_keys(&c,DMC_KEYS_IDLE,first,0));
        assert(dc_chord_keys(&c,DMC_KEYS_IDLE,7,30000)==7);
        assert(!dc_chord_keys(&c,DMC_KEYS_DEBUG,6,155000));
        assert(!dc_chord_keys(&c,DMC_KEYS_DEBUG,6,235000));
        assert(dc_chord_keys(&c,DMC_KEYS_DEBUG,6,270000)==6);
    }
    // Ineligible edges may not turn into a shortcut on wake, timeout
    // of an icon, or leaving a submenu with the keys still down.
    for(int m=DMC_KEYS_GAME;m<=DMC_KEYS_DEBUG;m++){
        for(int first=2;first<=6;first+=2){
            DcChords c={0};
            assert(dc_chord_keys(&c,m,first,0)!=DMC_SETTINGS);
            for(int ms=5;ms<=2500;ms+=5)
                assert(dc_chord_keys(&c,DMC_KEYS_IDLE,6,ms*1000)!=DMC_SETTINGS);
        }
    }
    for(int first=1;first<=5;first++){
        DcChords c={0};
        for(int ms=0;ms<=2500;ms+=5){
            int k=dc_chord_keys(&c,DMC_KEYS_IDLE,first,ms*1000);
            assert(k!=DMC_SETTINGS && (ms<35 || k==first));
        }
        // Adding another button late does not steal a native long press.
        assert(dc_chord_keys(&c,DMC_KEYS_IDLE,6,2505000)==6);
    }
    // Solo C must stay out of the cartridge until a short release.
    DcHostKeys host={0};
    for(int ms=0;ms<=2000;ms+=5){
        assert(!dc_game_keys(&host,4,ms*1000));
        assert(host.held && !host.combo && host.start==0);
    }
    host=(DcHostKeys){0};
    assert(!dc_game_keys(&host,4,0));
    assert(dc_game_keys(&host,0,75000)==4);
    assert(dc_game_keys(&host,2,90000)==2);
    assert(!dc_game_keys(&host,0,95000));
    // A partial release must not turn a chord into a host hold.
    assert(dc_game_keys(&host,6,100000)==6);
    assert(dc_game_keys(&host,4,2400000)==4 && host.combo);
    assert(!dc_game_keys(&host,0,2500000));
}
""", text=True, check=True)
            subprocess.run([exe], cwd=tmp, check=True)
