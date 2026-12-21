"""AMOLED 2.16 Wavie 1.12.0 USB updater. No repartition, erase-all, bootloader or NVS writes."""
from pathlib import Path
import argparse, binascii, datetime, hashlib, json, os, re, struct, subprocess, sys, traceback
ROOT = Path(__file__).resolve().parent
BUILD = ROOT / "build-amoled216"
EXPECTED_APP_VERSION = "1.12.0-r45a26-diginow2.4"
FLASH_SIZE = 0x1000000
USB_ID = (0x303A, 0x1001)
PREFIX = [("nvs",1,2,0x9000,0x6000,0),("phy_init",1,1,0xf000,0x1000,0)]
def layout(size):
    # Exact layouts from the original R3k and official partitions.csv.
    # The ROM store begins at the next 64 KiB boundary, not immediately
    # after the two 4 KiB OTA selection sectors.
    if size not in (0x200000, 0x300000):
        raise RuntimeError(f"Unsupported app slot size: {size:#x}")
    ota = 0x10000 + 2*size
    cache = (ota + 0x2000 + 0xffff) & ~0xffff
    return PREFIX + [("ota_0",0,16,0x10000,size,0),
                     ("ota_1",0,17,0x10000+size,size,0),
                     ("otadata",1,0,ota,0x2000,0),
                     ("rom_cache",1,0x40,cache,FLASH_SIZE-cache,0)]
def digest(b): return hashlib.sha256(b).hexdigest()
def require(ok, msg):
    if not ok: raise RuntimeError(msg)
def table(b):
    rows=[]
    for i in range(0,min(len(b),0xc00),32):
        rec=b[i:i+32]
        if len(rec)!=32: break
        if rec[:2]==b'\xeb\xeb':
            require(rec[2:16]==b'\xff'*14 and rec[16:]==hashlib.md5(b[:i]).digest(),"Partition MD5 mismatch")
            require(all(v==255 for v in b[i+32:]),"Unexpected data after partition MD5")
            return rows
        m,t,st,off,n,label,flags=struct.unpack("<HBBII16sI",rec)
        require(m==0x50aa,"Invalid partition entry")
        rows.append((label.split(b'\0',1)[0].decode("ascii"),t,st,off,n,flags))
    raise RuntimeError("Partition MD5 missing")
def show_table(rows, title):
    print(title, flush=True)
    for label,t,st,off,n,flags in rows:
        print(f"  {label:12s} type={t:#04x} subtype={st:#04x} offset={off:#08x} size={n:#08x} flags={flags:#x}", flush=True)

def image(raw, exact=True):
    require(len(raw)>=256 and raw[0]==0xe9 and 1<=raw[1]<=16 and struct.unpack_from("<H",raw,12)[0]==9,
            "Not an ESP32-S3 application image")
    pos=24; checksum=0xef
    for _ in range(raw[1]):
        require(pos+8<=len(raw),"Truncated segment header")
        _,n=struct.unpack_from("<II",raw,pos); pos+=8
        require(n<=len(raw)-pos,"Truncated segment")
        for v in raw[pos:pos+n]: checksum ^= v
        pos+=n
    end=(pos+16)&~15
    require(end+32<=len(raw) and raw[end-1]==checksum and raw[23]==1,"Invalid image checksum or missing appended SHA256")
    require(hashlib.sha256(raw[:end]).digest()==raw[end:end+32],"Image SHA256 mismatch")
    if exact: require(end+32==len(raw),"Unexpected trailing data in application file")
    require(struct.unpack_from("<I",raw,32)[0]==0xabcd5432,"ESP app descriptor missing")
    def field(off): return raw[off:off+32].split(b'\0',1)[0].decode("ascii")
    project,version=field(80),field(48)
    require(project=="tamanest_amoled216_r45",f"Wrong application project: {project}")
    return raw[:end+32], version
def load_build():
    path=BUILD/"tamanest_amoled216_r45.bin"
    require(path.is_file(),"Firmware not found. Run MULTIBOOT_BUILD.cmd first.")
    b,ver=image(path.read_bytes())
    require(ver==EXPECTED_APP_VERSION,f"Wrong firmware version: found {ver!r}, expected {EXPECTED_APP_VERSION!r}. Run MULTIBOOT_BUILD_INCREMENTAL.cmd.")
    require(len(b)<=0x300000,f"Firmware exceeds 3 MiB slot: {len(b):#x} bytes")
    build_rows = table((BUILD/"partition_table/partition-table.bin").read_bytes())
    if build_rows != layout(0x300000):
        show_table(build_rows, "Actual build partition table:")
        show_table(layout(0x300000), "Expected official partition table:")
        raise RuntimeError("Unexpected build partition table")
    stamp=BUILD/"validated_app.json"
    require(stamp.is_file(),"No validated successful build; run MULTIBOOT_BUILD_INCREMENTAL.cmd")
    info=json.loads(stamp.read_text(encoding="utf-8"))
    require(info.get("sha256")==digest(b) and info.get("project")=="tamanest_amoled216_r45" and info.get("version")==ver and info.get("bytes")==len(b),"Build validation receipt differs")
    print("Official build partition table verified (ROM cache 0x620000 / 0x9e0000).", flush=True)
    print(f"Firmware {ver}: {len(b)} bytes, SHA256 {digest(b)}")
    return b
def auto_port():
    from serial.tools import list_ports
    found=sorted({p.device for p in list_ports.comports()
                  if (p.vid,p.pid)==USB_ID and re.fullmatch(r"COM[1-9][0-9]*",p.device,re.I)})
    require(len(found)==1,f"Connect only the AMOLED 2.16 USB. Expected one native Serial/JTAG port; found {found}")
    return found[0]
class Device:
    def __init__(self,port): self.port=port
    def cmd(self,*args,after="no-reset",baud="460800"):
        argv=[sys.executable,"-u","-m","esptool","--chip","esp32s3","--port",self.port,
              "--baud",baud,"--after",after,*map(str,args)]
        print(">", subprocess.list2cmdline(argv),flush=True)
        with subprocess.Popen(argv,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True,
                              encoding="utf-8",errors="replace") as child:
            lines=[]
            for line in child.stdout:
                print(line.rstrip(),flush=True);lines.append(line)
            require(child.wait()==0,f"esptool failed: {args[0]}")
        return "".join(lines)
    def identity(self):
        require(auto_port()==self.port,"USB port changed")
    def capacity(self):
        output=self.cmd("flash-id",baud="115200")
        require(re.search(r"(?i)(?:Detected )?flash size:\s*16\s*MB\b",output),"Expected 16 MB flash")
    def read(self,addr,size,path):
        self.cmd("read-flash",hex(addr),hex(size),path)
        b=path.read_bytes()
        require(len(b)==size,"Incomplete flash read")
        return b
    def verify(self,addr,path): self.cmd("verify-flash",hex(addr),path)
    def write(self,addr,path): self.cmd("write-flash","--flash-mode","keep","--flash-freq","keep","--flash-size","keep",hex(addr),path,baud="2000000")
def active(raw):
    require(len(raw)==0x2000,"Incomplete OTA metadata")
    records=[]
    for idx in (0,1):
        rec=raw[idx*0x1000:idx*0x1000+32]
        if rec==b'\xff'*32: continue
        seq,state,crc=struct.unpack("<I20xII",rec)
        require(0<seq<0xffffffff and crc==binascii.crc32(rec[:4],0xffffffff),
                "Invalid OTA selection CRC/sequence; stop")
        require(state in (0,1,2,3,4,0xffffffff),"Unknown OTA state")
        if state not in (3,4): records.append((seq,state,idx))
    if not records:
        require(raw==b'\xff'*len(raw),"No confirmed boot slot")
        return 0,0,None
    records.sort(reverse=True)
    require(len(records)==1 or records[0][0]!=records[1][0],"Ambiguous OTA selection")
    seq,state,idx=records[0]
    require(state in (2,0xffffffff),"Previous OTA trial not yet confirmed; boot it first")
    return (seq-1)%2,seq,idx
def plan(raw):
    slot,seq,idx=active(raw)
    target=1-slot
    newseq=seq+1
    if (newseq-1)%2!=target: newseq+=1
    require(newseq<0xffffffff,"OTA sequence exhausted")
    sector=0 if idx is None else 1-idx
    # ESP_OTA_IMG_NEW: bootloader with rollback enabled starts trial;
    # the integrated firmware confirms at menu. Old selected sector is untouched.
    seqbytes=struct.pack("<I",newseq)
    rec=seqbytes+b'\xff'*20+struct.pack("<II",0,binascii.crc32(seqbytes,0xffffffff))
    return slot,target,sector,newseq,rec.ljust(0x1000,b'\xff')
def save_json(path,d):
    temp=path.with_suffix(".tmp");temp.write_text(json.dumps(d,indent=2),encoding="utf-8");os.replace(temp,path)
def update(dev, check=False):
    app=load_build()
    dev.identity();dev.capacity()
    stamp=datetime.datetime.now().strftime("%Y%m%d_%H%M%S_%f")
    folder=ROOT/"update_transactions"/stamp;folder.mkdir(parents=True,exist_ok=False)
    # Read only the partition table and small OTA selection metadata.
    tab=dev.read(0x8000,0x1000,folder/"partition_table.bin")
    rows=table(tab)
    size=rows[2][4] if len(rows)>2 else 0
    if size not in (0x200000,0x300000) or rows != layout(size):
        show_table(rows, "Actual device partition table:")
        if size in (0x200000,0x300000):
            show_table(layout(size), "Expected device partition table:")
        raise RuntimeError("Only official 2 MiB or 3 MiB layouts supported. No flash writes.")
    require(len(app)<=size,"Firmware does not fit existing partition")
    otaoff=rows[4][3]
    ota=dev.read(otaoff,0x2000,folder/"otadata_before.bin")
    slot,target,sector,seq,selection=plan(ota)
    activeoff,targetoff=rows[2+slot][3],rows[2+target][3]
    print(f"Layout: {size/1048576:.1f} MiB; active ota_{slot} at {activeoff:#x}; target ota_{target} at {targetoff:#x}")
    # Read only the selected application's header, not its contents.
    header=dev.read(activeoff,0x100,folder/"active_header.bin")
    require(header[0]==0xe9 and struct.unpack_from("<H",header,12)[0]==9
            and struct.unpack_from("<I",header,32)[0]==0xabcd5432,
            "Active slot has no valid ESP32-S3 app header")
    project=header[80:112].split(b'\0',1)[0].decode("ascii",errors="replace")
    require(project in ("tamanest","tamanest_amoled216_r45"),
            f"Wrong active project: {project!r}. Only AMOLED 2.16 firmware accepted; no writes.")
    print("Active project:",project)
    print("Previous app version:",header[48:80].split(b'\0',1)[0].decode("ascii",errors="replace"))
    if check:
        print("Preflight OK. No flash writes. No full backup.")
        dev.cmd("flash-id",after="hard-reset",baud="115200")
        return
    print("Full flash backup: DISABLED. SD, NVS and ROM cache will not be written.")
    candidate=folder/"validated_app.bin";candidate.write_bytes(app)
    sel=folder/"new_ota_sector.bin";sel.write_bytes(selection)
    metadata={"layout_size":size,"previous_slot":slot,"target_slot":target,
              "previous_address":activeoff,"target_address":targetoff,"ota_sector_address":otaoff+sector*0x1000,
              "new_sequence":seq,"full_backup":False,"new_app_sha256":digest(app),"phase":"preflight_complete"}
    mf=folder/"transaction.json";save_json(mf,metadata)
    dev.identity()
    require(dev.read(0x8000,0x1000,folder/"table_recheck.bin")==tab,"Table changed")
    require(dev.read(otaoff,0x2000,folder/"ota_recheck.bin")==ota,"OTA selection changed")
    require(candidate.read_bytes()==app,"Staged application changed before write")
    metadata["phase"]="app_write_started";save_json(mf,metadata)
    print("Writing ONLY inactive app slot:",hex(targetoff))
    dev.write(targetoff,candidate)
    dev.verify(targetoff,candidate)
    metadata["phase"]="app_verified";save_json(mf,metadata)
    dev.identity()
    require(dev.read(otaoff,0x2000,folder/"ota_pre_commit.bin")==ota,"OTA selection changed before commit")
    address=otaoff+sector*0x1000
    # One sector only, never the active selection sector.
    metadata["phase"]="selection_write_started";save_json(mf,metadata)
    print("Selecting verified new slot:",hex(address))
    dev.write(address,sel);dev.verify(address,sel)
    expected=bytearray(ota);expected[sector*0x1000:(sector+1)*0x1000]=selection
    require(dev.read(otaoff,0x2000,folder/"otadata_after.bin")==expected,"OTA read-back differs")
    metadata["phase"]="selection_verified";save_json(mf,metadata)
    print("UPDATE VERIFIED. Old app slot, partition table, bootloader, NVS and ROM cache not written.")
    print("Transaction log:",mf)
    dev.cmd("flash-id",after="hard-reset",baud="115200")
    print("Reset requested. Verify boot on AMOLED 2.16. Do not reinstall from the upstream website if keeping R45 Classics.")
class Tee:
    def __init__(self,*streams): self.streams=streams
    def write(self,s):
        for f in self.streams: f.write(s);f.flush()
        return len(s)
    def flush(self):
        for f in self.streams: f.flush()
def acquire_lock(root, locking=None):
    # Keep the SAME lock as earlier updater releases. Never delete or bypass it.
    # A byte range may be locked beyond EOF (including a new empty file).
    if locking is None:
        if os.name != "nt":
            return None
        import msvcrt
        locking = lambda fd: msvcrt.locking(fd, msvcrt.LK_NBLCK, 1)
    path = root / ".update_auto.lock"
    try:
        handle = path.open("a+b")
    except OSError as exc:
        raise RuntimeError(f"Cannot open update lock {path}: {exc}. Check folder access.") from exc
    try:
        handle.seek(0)
        locking(handle.fileno())
    except OSError as exc:
        handle.close()
        raise RuntimeError(
            f"Cannot acquire update lock {path}: {exc}. "
            "Another updater may still be running. Close the previous updater and its "
            "esptool process before retrying; do not delete the lock or interrupt an active write."
        ) from exc
    return handle

def main():
    ap=argparse.ArgumentParser();ap.add_argument("--check",action="store_true");args=ap.parse_args()
    # Acquire before opening the log: a refused second run must not truncate
    # the first run's log or touch the device.
    try:
        lock=acquire_lock(ROOT)
    except (Exception,KeyboardInterrupt) as exc:
        print("STOP (before USB access):",str(exc),flush=True)
        print("Previous UPDATE_AUTO.log was preserved. No device access by this invocation.",flush=True)
        return 1
    original=sys.stdout; olderr=sys.stderr
    try:
        path=ROOT/"UPDATE_AUTO.log"
        try:
            log=path.open("w",encoding="utf-8")
        except OSError as exc:
            print(f"STOP (opening log {path}): {exc}",flush=True)
            return 1
        with log:
            sys.stdout=sys.stderr=Tee(original,log)
            try:
                print("TamaNest Wavie 1.12.0 + Rurounik Vintage AMOLED 2.16 | USB OTA update | write baud 2000000")
                print("Exclusive updater lock acquired. Detecting native USB port.")
                update(Device(auto_port()),args.check)
                return 0
            except (Exception,KeyboardInterrupt) as exc:
                print(f"STOP: {type(exc).__name__}: {exc}")
                traceback.print_exc()
                print("Check UPDATE_AUTO.log and update_transactions transaction state.")
                print("No repartition or full erase was attempted. If a write had begun, check the recorded transaction phase.")
                return 1
            finally:
                sys.stdout=original;sys.stderr=olderr
    finally:
        if lock is not None: lock.close()
if __name__=="__main__": sys.exit(main())
