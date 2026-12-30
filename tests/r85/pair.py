# SPDX-License-Identifier: GPL-3.0-or-later
"""Two isolated S3 network stacks, sharing only the public endpoint and a PIN."""
import hashlib, subprocess, re, tempfile, shutil, time, atexit, queue, threading
from pathlib import Path
deadline=0
class Board:
    def __init__(self,folder,name,board):
        self.q=queue.Queue()
        self.log=[]
        self.marks={}
        self.name=name
        f=str(Path(folder)/(name+'.bin'))
        shutil.copyfile(board+".bin",f)
        args=['qemu-system-xtensa','-machine','esp32s3','-nographic','-no-reboot',
              '-monitor','none','-serial','stdio','-m','8M',
              '-global','driver=ssi_psram,property=is_octal,value=true',
              '-nic','user,model=open_eth','-drive','if=mtd,file='+f+',format=raw']
        self.proc=subprocess.Popen(args,stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.STDOUT)
        atexit.register(self.close)
        def read():
            for b in self.proc.stdout:
                line=b.decode('ascii','replace').strip()
                if line in ('TN START','TN CLOSED'):self.marks[line]=time.monotonic()
                self.q.put(line)
            self.q.put(None)
        threading.Thread(target=read,daemon=True).start()
    def wait(self,prefix):
        while time.monotonic()<deadline:
            try:x=self.q.get(timeout=1)
            except queue.Empty:continue
            if x is None:break
            if not x:continue
            if "TN PIN " not in x:self.log.append(x)
            if prefix in x:return x.split(prefix,1)[1]
            if any(t in x for t in ["TN ERROR","TN FAIL","Guru Meditation","abort()","assert failed"]):break
        print(self.name,'stopped waiting for',prefix)
        for item in self.log[-26:]:print(re.sub(r"\d{6,}", "####",item)[:200])
        raise RuntimeError("S3 test stopped")
    def command(self,data):
        assert len(data)==8
        self.proc.stdin.write(data.encode('ascii'))
        self.proc.stdin.flush()
    def close(self):
        if self.proc.poll() is None:
            self.proc.kill()
            self.proc.wait()

# SHA-256 of F + 32 lowercase hex digits four times without delimiters.
# Reference values from tests/r85/cartridge/run.mjs, no private inputs in CI.
cases=[
    ("DMC-DMC", "629490b790a19743decf921a4c536b1cab57c0234e395ed0bc8d36c6f14b5042"),
    ("Pen-Pen (P)", "9742993bc664a2c856551c91a1287c7be76141f5ee261d5b4855f67ebca5aaed"),
    ("DMC-Pen", "6c8f7f2b938b05747f838347ff5f8202956a025da5bbf6f9e55b67a13b1cd092"),
    ("Pen-DMC", "4d0469fa2d153b7b47c71902ae9eca47a81f268509593d9407534d30a3f18bd6"),
    ("Pen-Pen (D)", "eb1a203d4aa7941c07b2710f0c5b1a9567da40992832b6077d3b51a98fcaa887"),
]
# Digimon and Plus use different IP budgets. These digests come from
# two offline Plus cartridges. Include their intervening wakeup request.
cases += [
    ("CC", "5f5eeebad4b7cd12f7f0e10e12e7b3f52da7fab8d8fcdfb15ef653197f4a8d44"),
    ("HH", "9f577f16dbee8fd4a65ae5d4c2a295190fcab51b02a129b6091885968703402b"),
    ("TC", "18390af9c0e76535a9fe8245f64ca30c0821419332836c547d220f8b6365257d"),
    ("CT", "027ea0526d6b08baa93990689713e1e343bf6b7aa2cfd240132fc7019ad413ee"),
]
seen=set()
# Exercise both HOST/JOIN directions with mixed firmware and an LCD pair.
cases += [(m,None) for m in ("II","VI","LL","FF","GR","MM")]
for index in [*range(9),5,6,9,10,11,12,13,14]:
    label,digest=cases[index]
    if index>=9:
        hb,jb=[("lcd","amoled"),("amoled","lcd"),("lcd","lcd"),("amoled","amoled"),("lcd","amoled"),("amoled","lcd")][index-9]
    elif index<5:
        hb,jb="amoled","lcd"
    elif index in seen:
        hb,jb="lcd","lcd"
    else:
        hb,jb=("lcd","amoled") if index%2 else ("amoled","lcd")
    seen.add(index)
    mode="P" if index==1 else "D"
    deadline=time.monotonic()+175
    with tempfile.TemporaryDirectory() as folder:
        h=Board(folder,'host',hb)
        j=Board(folder,'join',jb)
        try:
            h.wait('TN READY')
            j.wait('TN READY')
            start=time.monotonic()
            h.command('H'+chr(48+index)+'000000')
            pin=h.wait('TN PIN ')
            assert re.fullmatch('[0-9]{6}',pin)
            print('HOST displayed six digits after %.2fs'%(time.monotonic()-start),flush=True)
            time.sleep(2)
            j.command('J'+chr(48+index)+pin)
            # Report the actual JOIN failure before HOST's room expires.
            j.wait('TN PAIRED')
            h.wait('TN PAIRED')
            paired=time.monotonic()
            if index>=9:
                turns=[50,74,154,192,266,154][index-9]
                for board,variant,role,symbol in [(h,hb,'H',label[0]),(j,jb,'J',label[1])]:
                    board.wait('TN PASS '+role+' '+symbol)
                    assert 'TN UART %d %d'%(turns//2,turns//2) in board.log
                    assert any(x.startswith("TN LCD RESERVE ") for x in board.log)==(variant=="lcd")
                begin=(h if index&1 else j).marks["TN START"]
                elapsed=max(q.marks["TN CLOSED"] for q in (h,j))-begin
                print('R89',label,hb,'to',jb,'passed',turns,'synthetic UART bursts, B to both confirmations %.3fs, paired to exit %.3fs'%(elapsed,time.monotonic()-paired))
                continue
            if index>=5:
                first=0 if index%2 else 1
                h.wait('TN PASS H '+label[first])
                j.wait('TN PASS J '+label[1-first])
                frames=sorted((int(t),f) for board in (h,j) for line in board.log
                              for t,f in re.findall(r'TN PLUS RX ([0-4]) (F[0-9a-f]{48})',line))
                assert [t for t,_ in frames]==list(range(5))
                wire=[f for _,f in frames]
                wire.insert(1,'Y')
                received=hashlib.sha256(''.join(wire).encode()).hexdigest()
                assert received==digest
                for board,variant in ((h,hb),(j,jb)):
                    mem=[s for s in board.log if s.startswith('TN LCD RESERVE ')]
                    assert len(mem)==int(variant=='lcd')
                    if mem:print(board.name,mem[0])
                print('R87',label,hb,'to',jb,'two ESP32-S3 VMs passed, 5 packets, repeat and dual confirmation, %.2fs'%(time.monotonic()-paired),received)
                continue
            h.wait('TN PASS H '+mode)
            j.wait('TN PASS J '+mode)
            frames=sorted((int(t),f) for board in (h,j) for line in board.log
                          for t,f in re.findall(r'TN RX ([0-3]) (F[0-9a-f]{32})',line))
            assert [t for t,_ in frames]==list(range(4))
            received=hashlib.sha256(''.join(f for _,f in frames).encode()).hexdigest()
            assert received==digest, "public records differ from the cartridge pair"
            print(label,'two ESP32-S3 VMs passed (4 records and confirmation), %.2fs from pairing'%(time.monotonic()-paired),received)
        finally:
            h.close()
            j.close()
