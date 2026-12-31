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
cases += [(m,None) for m in ("II","VI","LL","FF","GR","MM","PLAY","SN","NS","AA","OO","QQ","UL","LU","BM","MB")]

def check_reserve(board,variant):
    lines=[l for l in board.log if l.startswith("TN RAM RESERVE ")]
    assert len(lines)==1 and int(lines[0].split()[3]) >= 65536-2048
    assert lines[0].split()[-1]==variant
    print(board.name,lines[0])

# Run iD L PLAY in every direction and on both same-panel combinations.
A,L="amoled","lcd"
pairs=[(i,A,L) for i in range(5)]
pairs.extend([(5,L,A),(6,A,L),(7,L,A),(8,A,L),(5,L,L),(6,L,L)])
pairs.extend([(9,L,A),(10,A,L),(11,A,L),(11,L,A),(11,A,A),(11,L,L),
              (12,A,A),(13,L,A),(14,A,L)])
pairs.extend([(16,A,L),(17,L,A),(18,L,A),(19,A,L),(20,A,L)])
pairs.extend([(21,A,L),(22,L,A),(23,L,A),(24,A,L)])
cases += [(m,None) for m in ("xr","rx","gr","pp","am","xx","dd")]
# Exercise number entry before the other families. These use the firmware's
# own TLS stack, real keypad and both boards the user tried.
pairs=[(25,A,A),(25,A,L),(26,L,A),(27,A,L),(28,A,A),(29,A,L),(30,A,L),(31,L,A)]+pairs
cases += [('W',None)]+[('J',None)]*4
pairs=[(32,A,L),(33,L,A),(34,A,L),(35,A,A),(36,L,L)]+pairs
for index,hb,jb in pairs:
    label,digest=cases[index]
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
            if index>=32:
                for board,variant,role in [(h,hb,'H'),(j,jb,'J')]:
                    board.wait('TN PASS '+role+' '+label)
                    check_reserve(board,variant)
                frames=sorted(int(t) for board in (h,j) for line in board.log
                              for t in re.findall(r'TN RX ([0-3]) F[0-9a-f]{32}',line))
                assert frames==list(range(2 if index in (33,36) else 4))
                print('R103',label,hb,'to',jb,'paired,',len(frames),'records and confirmation verified')
                continue
            if index>=25:
                for board,variant,role,symbol in [(h,hb,'H',label[0]),(j,jb,'J',label[1])]:
                    board.wait('TN PASS '+role+' '+symbol)
                    check_reserve(board,variant)
                print("R99 4U",label,hb,"to",jb,"two S3s paired by keypad, both confirmed, records verified")
                continue
            if index>=9:
                turns=[50,74,154,192,266,154,0,158,158,154,230,256,154,154,154,154][index-9]
                for board,variant,role,symbol in [(h,hb,'H',label[0]),(j,jb,'J',label[1])]:
                    board.wait('TN PASS '+role+' '+symbol)
                    assert 'TN UART %d %d'%(turns//2,turns//2) in board.log
                    check_reserve(board,variant)
                begin=(h if index&1 else j).marks["TN START"]
                elapsed=max(q.marks["TN CLOSED"] for q in (h,j))-begin
                print('R95',label,hb,'to',jb,'passed',turns,'synthetic UART bursts, B to both confirmations %.3fs, paired to exit %.3fs'%(elapsed,time.monotonic()-paired))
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
                    check_reserve(board,variant)
                print('R95',label,hb,'to',jb,'two ESP32-S3 VMs passed, 5 packets, repeat and dual confirmation, %.2fs'%(time.monotonic()-paired),received)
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

# Mixed panels. Every S3 owns a separate TLS session and processes its own
# stream. Use dummy UART data in CI. Never log a PIN or a transferred body.
for variants in ((A,L,A,L),(L,A,L,A)):
    deadline=time.monotonic()+160
    with tempfile.TemporaryDirectory() as folder:
        peers=[Board(folder,'ps'+str(i),v) for i,v in enumerate(variants)]
        try:
            for peer in peers:
                peer.wait('TN READY')
            host=peers[0]
            host.command('H'+chr(48+15)+'000000')
            code=host.wait('TN PIN ')
            assert re.fullmatch('[0-9]{6}',code)
            for peer in peers[1:]:
                peer.command('J'+chr(48+15)+code)
            for i,peer in enumerate(peers):
                peer.wait('TN PASS '+('J W' if i else 'H 4'))
                assert ('TN GROUP 63' if i else 'TN GROUP 78') in peer.log
                check_reserve(peer,variants[i])
            print('R92 P’s: four ESP32-S3 TLS peers confirmed, host',variants[0],
                  '78 upload parts, 63 parts per guest, all patterns verified')
        finally:
            for peer in peers:
                peer.close()
