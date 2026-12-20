import binascii
import hashlib
import io
import json
from pathlib import Path
import struct
import tempfile
import unittest
from contextlib import redirect_stdout
from unittest.mock import patch
import update_auto_amoled as old
import update_fast_amoled as fast

APP = bytes((i % 251 for i in range(0x12000)))

def partition_table(size):
    b = b''.join(struct.pack('<HBBII16sI', 0x50aa,t,st,off,n,label.encode().ljust(16,b'\0'),flags)
                 for label,t,st,off,n,flags in old.layout(size))
    b += b'\xeb\xeb' + b'\xff'*14 + hashlib.md5(b).digest()
    return b.ljust(0x1000,b'\xff')

def selection(seq,state=2):
    b=struct.pack('<I',seq)
    return (b+b'\xff'*20+struct.pack('<II',state,binascii.crc32(b,0xffffffff))).ljust(0x1000,b'\xff')

class FakeAPI:
    CHIP_NAME='ESP32-S3'
    IS_STUB=True
    def __init__(self,size=0x300000,slot=0,state=2,fail=None):
        self.mem=bytearray(b'\xff'*old.FLASH_SIZE)
        self.calls=[]; self.fail=fail; self.ota=0x10000+2*size
        self.active=0x10000+slot*size; self.target=0x10000+(1-slot)*size
        self.mem[0x8000:0x9000]=partition_table(size)
        self.mem[self.ota:self.ota+0x1000]=selection(slot+1,state)
        header=bytearray(0x100);header[0]=0xe9;struct.pack_into('<H',header,12,9);struct.pack_into('<I',header,32,0xabcd5432);header[48:53]=b'1.9.1';header[80:88]=b'tamanest'
        self.mem[self.active:self.active+len(header)]=header
        self.initial=bytes(self.mem)
    def connect_esp(self,**kw): self.calls.append(('connect',kw));return self
    def run_stub(self,esp): self.calls.append(('stub',));return self
    def attach_flash(self,esp): self.calls.append(('attach',))
    def detect_flash_size(self,esp): return '8MB' if self.fail=='capacity' else '16MB'
    def change_baud(self,baud): self.calls.append(('baud',baud))
    def read_flash(self,esp,a,n,**kw):
        self.calls.append(('read',a,n));return bytes(self.mem[a:a+n])
    def write_flash(self,esp,items,**kw):
        assert kw['erase_all'] is False and kw['force'] is False and kw['compress'] is True
        a,b=items[0];self.calls.append(('write',a,len(b)))
        assert a in (self.target,self.ota+0x1000)
        if self.fail=='write': raise RuntimeError('write failed')
        self.mem[a:a+len(b)]=b
    def verify_flash(self,esp,items,**kw):
        a,b=items[0];self.calls.append(('verify',a,len(b)))
        if self.fail=='verify' or (self.fail=='selection_verify' and a!=self.target): raise RuntimeError('verify failed')
        assert self.mem[a:a+len(b)]==b
    def reset_chip(self,esp,mode):self.calls.append(('reset',mode))
    def __exit__(self,*exc):self.calls.append(('close',))

class Test(unittest.TestCase):
    def execute(self,api,check=False,error=False):
        with tempfile.TemporaryDirectory() as d, patch.object(old,'ROOT',Path(d)), patch.object(old,'load_build',return_value=APP), patch.object(fast,'auto_port',return_value='COM7'),redirect_stdout(io.StringIO()):
            with fast.Device('COM7',api) as dev:
                if error:
                    with self.assertRaises(RuntimeError): old.update(dev,check)
                else: old.update(dev,check)
            paths=list(Path(d).glob('update_transactions/*/transaction.json'))
            metadata=json.loads(paths[0].read_text()) if paths else None
        self.assertEqual(sum(c[0]=='connect' for c in api.calls),1)
        self.assertEqual(sum(c[0]=='stub' for c in api.calls),1)
        self.assertEqual(sum(c[0]=='close' for c in api.calls),1)
        return metadata
    def test_success_both_slots_and_layouts(self):
        for size in (0x200000,0x300000):
            for slot in (0,1):
                with self.subTest(size=size,slot=slot):
                    a=FakeAPI(size,slot); m=self.execute(a)
                    self.assertEqual(m['phase'],'selection_verified')
                    w=[c for c in a.calls if c[0] in ('write','verify','reset')]
                    self.assertEqual([c[0] for c in w],['write','verify','write','verify','reset'])
                    self.assertEqual(w[0][1],a.target);self.assertEqual(w[2][1],a.ota+0x1000)
                    expected=bytearray(a.initial);expected[a.target:a.target+len(APP)]=APP
                    expected[a.ota+0x1000:a.ota+0x2000]=selection(slot+2,0)
                    self.assertEqual(a.mem,expected)
    def test_check(self):
        a=FakeAPI();self.assertIsNone(self.execute(a,check=True));self.assertEqual(a.mem,a.initial)
        self.assertFalse(any(c[0]=='write' for c in a.calls));self.assertEqual(sum(c[0]=='reset' for c in a.calls),1)
    def test_verify_failure_no_commit(self):
        a=FakeAPI(fail='verify');m=self.execute(a,error=True);self.assertEqual(m['phase'],'app_write_started')
        self.assertEqual(a.mem[a.ota:a.ota+0x2000],a.initial[a.ota:a.ota+0x2000]);self.assertFalse(any(c[0]=='reset' for c in a.calls))
    def test_write_failure_no_commit(self):
        a=FakeAPI(fail='write');self.execute(a,error=True);self.assertEqual(a.mem,a.initial)
    def test_capacity_failure(self):
        a=FakeAPI(fail='capacity');self.execute(a,error=True);self.assertEqual(a.mem,a.initial)
    def test_unconfirmed_previous(self):
        a=FakeAPI(state=1);self.execute(a,error=True);self.assertEqual(a.mem,a.initial)
    def test_selection_verify_failure(self):
        a=FakeAPI(fail='selection_verify');m=self.execute(a,error=True);self.assertEqual(m['phase'],'selection_write_started');self.assertFalse(any(c[0]=='reset' for c in a.calls));self.assertEqual(a.mem[a.ota:a.ota+0x1000],a.initial[a.ota:a.ota+0x1000])
    def test_wrong_board(self):
        a=FakeAPI();a.mem[a.active+80:a.active+112]=b'tamanest_lcd154'.ljust(32,b'\0');self.execute(a,error=True);self.assertFalse(any(c[0]=='write' for c in a.calls))
    def test_bad_table(self):
        a=FakeAPI();a.mem[0x8000]=0;self.execute(a,error=True);self.assertFalse(any(c[0]=='write' for c in a.calls))

if __name__=='__main__': unittest.main(verbosity=2)
