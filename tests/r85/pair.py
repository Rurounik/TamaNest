# SPDX-License-Identifier: GPL-3.0-or-later
"""Two isolated S3 network stacks, sharing only the public endpoint and a PIN."""
import os, subprocess, re, tempfile, shutil, time, atexit, queue, threading
from pathlib import Path
deadline=0
class Board:
    def __init__(self,folder,name):
        self.q=queue.Queue()
        self.log=[]
        self.name=name
        f=str(Path(folder)/(name+'.bin'))
        shutil.copyfile("flash.bin",f)
        args=['qemu-system-xtensa','-machine','esp32s3','-nographic','-no-reboot',
              '-monitor','none','-serial','stdio','-m','8M',
              '-global','driver=ssi_psram,property=is_octal,value=true',
              '-nic','user,model=open_eth','-drive','if=mtd,file='+f+',format=raw']
        self.proc=subprocess.Popen(args,stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.STDOUT)
        atexit.register(self.close)
        def read():
            for b in self.proc.stdout:self.q.put(b.decode('ascii','replace').strip())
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

for mode in "DP":
    deadline=time.monotonic()+110
    with tempfile.TemporaryDirectory() as folder:
        h=Board(folder,'host')
        j=Board(folder,'join')
        try:
            h.wait('TN READY')
            j.wait('TN READY')
            start=time.monotonic()
            h.command('H'+mode+'000000')
            pin=h.wait('TN PIN ')
            assert re.fullmatch('[0-9]{6}',pin)
            print('HOST displayed six digits after %.2fs'%(time.monotonic()-start),flush=True)
            time.sleep(2)
            j.command('J'+mode+pin)
            # Report the actual JOIN failure before HOST's room expires.
            j.wait('TN PAIRED')
            h.wait('TN PAIRED')
            paired=time.monotonic()
            h.wait('TN PASS H '+mode)
            j.wait('TN PASS J '+mode)
            print(mode,'two ESP32-S3 VMs passed (4 records and confirmation), %.2fs from pairing'%(time.monotonic()-paired))
        except RuntimeError:
            # This arm isolates the legacy IDF setting. An unrelated failure
            # (DNS, device boot, handshake timeout etc.) must still fail CI.
            if os.environ['CROSS']=='off' and any(
                re.search(r'(TLS 3000|code=-12288|handshake returned -0x3000)',x) for x in h.log
            ):
                print('Legacy setting reproduced TLS 3000 at HOST before pin')
                break
            raise
        finally:
            h.close()
            j.close()
