"""Replay the same private dumps on two releases. Linux, C++20."""
from pathlib import Path
from tempfile import TemporaryDirectory
from subprocess import run
import argparse

here = Path(__file__).resolve().parent
args = argparse.ArgumentParser()
args.add_argument("prior", type=Path, help="Extracted previous sources")
args.add_argument("bios", type=Path)
args.add_argument("roms", type=Path)
opt = args.parse_args()
bios = opt.bios.resolve(strict=True)
images = sorted(p.resolve() for p in opt.roms.glob("DMC_*.bin"))
if not images:
    args.error("No DMC_*.bin images in the selected directory")

def build(src, dst):
    core = src.resolve()/"components/dmc"
    run(["g++", "-O2", "-std=c++20", "-fno-rtti", "-fno-exceptions", "-Wno-subobject-linkage",
         "-DDMC_TEST", *(["-DDMC_CANDIDATE"] if dst.name=="candidate" else []), "-I", core, "-I", core/"compat", here/"dmc_profile.cpp", core/"gpce4.cpp",
         core/"st7735.cpp", core/"isa/unsp_amalgam.cpp", "-o", dst], check=True)

def sample(exe, image, mode):
    state = exe.parent/(image.name+".sav")
    if mode not in ("save","resume"):
        state = exe.parent/(exe.name+"."+mode+".sav")
    result = run([exe,bios,image,mode,state], text=True,
                 check=True, timeout=120, capture_output=True, cwd=exe.parent)
    return result.stdout.strip().splitlines()[-1]

with TemporaryDirectory() as folder:
    old,new = Path(folder)/"original",Path(folder)/"candidate"
    build(opt.prior,old)
    build(here.parent,new)
    for image in images:
        original = sample(old,image,"save")
        resumed = sample(new,image,"resume")
        if original != resumed:
            raise RuntimeError((image,original,resumed))
        print("Previous save to candidate",resumed,"PASS",flush=True)
        for mode in ["training40","clock40"]:
            a,b = [sample(e,image,mode).split(" "+mode+" ")[1].split() for e in (old,new)]
            if a[5:]!=b[5:] or a[2]!=b[2]:
                raise RuntimeError(("Frame sequence",image,mode,a,b))
            check = sorted(old.parent.glob("original."+mode+".sav.*"))
            assert len(check)==6
            for f in check:
                g = f.with_name(f.name.replace("original", "candidate"))
                x,y = f.read_bytes(),g.read_bytes()
                if x!=y:
                    diffs=[i for i,(p,q) in enumerate(zip(x,y)) if p!=q]
                    raise RuntimeError(("Snapshot mismatch",image,mode,f.name,diffs[:30]))
                f.unlink()
                g.unlink()
            n,m=(int(r[0].split("=")[1]) for r in (a,b))
            assert m<=n and int(b[4].split("=")[1])<=int(a[4].split("=")[1])
            print(image.stem,mode,n,m,"reduction %.2f%%"%(100*(1-m/n)) if n else "asleep",
                  a[3],b[3],a[4],b[4],b[5],"sequence + 6 states PASS",flush=True)
