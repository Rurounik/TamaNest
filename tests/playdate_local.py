"""Optional host comparison. Supply your own matching image, never distributed with this test."""
import sys,hashlib,tempfile,subprocess
from pathlib import Path
root=Path(__file__).resolve().parents[1]
core=root/'components/t18_core'
rom=Path(sys.argv[1]).resolve()
if hashlib.sha256(rom.read_bytes()).hexdigest()!='c4748cced46ab794162084787fdca44e21e7259c66cfa0123c75e593397f721d':
    sys.exit('Different image: the timed input sequence is specific to the tested Fantasy English file.')
wonder=Path(sys.argv[2]).resolve() if len(sys.argv)>2 else None
if wonder and hashlib.sha256(wonder.read_bytes()).hexdigest()!='546ddceb215eb70ffc983abb73a8ee5c7f4912671b5761963f7df6f5ba6aa7d5':
    sys.exit("Use the matching Wonder Garden image as the optional second argument.")
with tempfile.TemporaryDirectory() as td:
    exe=Path(td)/'pair'
    subprocess.run(['gcc','-std=gnu11','-O3','-include','stdio.h','-DT18_LINK','-DT18_IDLE_MEMO',
        '-DT18_FAST_LOOP','-DT18_CPU_SLOW=4','-DT18_THUMB_FAST','-DT18_ARM_FAST','-DT18_RADIO',
        '-I',str(core),'-I',str(root/'main'),str(root/'tests/peer_playdate.c'),str(core/'t18soc.c'),
        str(core/'t18cpu.c'),'-o',str(exe)],check=True)
    for mode in ('off','on'):
        subprocess.run([str(exe),str(rom),mode],check=True)
    if wonder:
        for a,b in ((rom,wonder),(wonder,rom),(wonder,wonder)):
            print(a.name,'->',b.name,flush=True)
            subprocess.run([exe,a,'on',b],check=True)
