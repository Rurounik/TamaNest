"""R79 dispatcher, timing, LCD and save tests. Optional file arguments are local only.
Order: Gyaoppi, Big Cat, Apollo 2, Apollo 8, Prince, Twins, Nikko. No game required in CI."""
from pathlib import Path
import os, re, subprocess, sys, tempfile
root=Path(__file__).resolve().parents[2]
paths=[str(Path(x).resolve(strict=True)) for x in sys.argv[1:]]
assert len(paths) in (0,7)
main=root/'main'
flags=['cc','-std=gnu17','-DCLS_HOST','-Wall','-Wextra','-Werror','-O2','-I',str(main)]
if os.getenv('R82_LCD')=='1':
    flags+=['-DCONFIG_TAMANEST_BOARD_LCD154=1']
if os.getenv('R79_SANITIZE'):
    flags+=['-fsanitize=address,undefined','-fno-sanitize-recover=all','-fno-omit-frame-pointer','-no-pie']
with tempfile.TemporaryDirectory() as tmp:
    def run(args):
        subprocess.run(args,cwd=tmp,check=True)
    run(flags+['-c',str(Path(__file__).resolve().with_suffix('.c')),'-o','check.o'])
    stubs=[]
    for row in subprocess.check_output(['nm','-u','check.o'],cwd=tmp,text=True).splitlines():
        sym=row.split()[-1]
        if re.fullmatch(r'(devil|dp|dt|fl|figure|mini|pmm|tn|t7|v3|vintage)_[a-zA-Z0-9_]+',sym):
            stubs.append(f'void {sym}(void) {{ __builtin_trap(); }}')
        if sym=='g_wram':
            stubs.append('unsigned char g_wram[8192];')
    Path(tmp,'other.c').write_text('\n'.join(stubs))
    run(flags+['check.o','other.c',str(main/'classic/splb20.c'),'-lm','-o','check'])
    run([str(Path(tmp,'check'))]+paths)
