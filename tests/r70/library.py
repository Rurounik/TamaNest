# SPDX-License-Identifier: GPL-3.0-or-later
"""Build with GCC on Linux. Execute the firmware scanner on a disposable card.
python3 tests/r70/library.py [--owned LABEL=path ...]
No original paths are passed to the test executable. All moves happen in tmp.
"""
from pathlib import Path
from tempfile import TemporaryDirectory
import argparse, shutil, subprocess, struct, hashlib
root=Path(__file__).resolve().parents[2]
def firmware():
    m=(root/'main/main.c').read_text()
    def region(a,b):
        start=m.index(a)
        return m[start:m.index(b,start+1)]
    return (r'''
#include <assert.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <dirent.h>
#include <sys/stat.h>
#include "tc.h"
#include "classic_game.h"
#include "classic/pokemini/pmmini_core.h"
#include "dmc.h"
#include "digivice.h"
#include "nano.h"
#include "tamagezi.h"
#define EXT_RAM_BSS_ATTR
#define ESP_LOGI(...) ((void)0)
#define ESP_LOGW(...) ((void)0)
#define heap_caps_malloc(size,c) malloc(size)
#define RF_SD "card"
#define NVS_READONLY 0
#define ESP_OK 0
#define nvs_open(...) 1
#define nvs_get_i32(...) 1
#define nvs_close(...) ((void)0)
typedef int nvs_handle_t;
static int s_rom_sort=1;
static bool rf_complete;
static bool deny;
static int simulated_rename(const char *from,const char *to) {
    if(deny || strstr(from,"/locked/")) return -1;
    return rename(from,to);
}
#define rename simulated_rename
''' +
    region('#define RF_VPETS','\n')+'\n'+
    region('static void str_lower(', 'static void rom_name_guess(')+
    region('typedef enum { M_UNKNOWN = 0','static const RomInfo *rom_info(')+
    region('static uint32_t rs_fnv(const uint8_t *p, size_t n)\n{','static bool rs_open(')+
    region('static bool rom_image_file(', '/* SD card folders')+
    region('static EXT_RAM_BSS_ATTR char s_rom_file[MAX_ROMS]', 'static void rf_scan(void);')+
    region('static const char *rf_folder(', 'static const char *rom_folder_of(')+
    region('typedef struct { char file[64]; char *path;', 'static void cls_sort(')+
    'static char s_pm_bios_path[RF_PATH_MAX];\nstatic void cls_finish(ClsRom *a,int n){cls_idx_save();}\n'+
    region('static bool cls_is_digimon(const ClsInfo *ci) {','static int cls_scan_cached(')+r'''
int main(int argc,char **argv) {
    s_rom_sort=atoi(argv[1]);
    deny=atoi(argv[2]);
    for(int pass=0;pass<3;pass++) {
        if(pass==2) s_ridx_n=s_cidx_n=-1;
        rf_scan();
        rom_idx_save();
        printf("%d %d %u %u %u %d\n",s_rom_count,s_cls_cache_n,rf_moved,rf_conflicts,rf_errors,rf_complete);
        if(pass)assert(rf_moved==0);
        for(int i=0;i<s_rom_count;i++) {
            char p[RF_PATH_MAX];
            rom_path(p,sizeof p,s_rom_file[i]);
            FILE *f=fopen(p,"rb"); assert(f);fclose(f);
            assert(!strcmp(s_ri_file[i],s_rom_file[i]));
        }
        for(int i=0;i<s_cls_cache_n;i++){
            FILE *f=fopen(s_cls_cache[i].path,"rb");assert(f);fclose(f);
        }
    }
    return 0;
}
''').replace('/sdcard/', 'card/')
def build(tmp):
    c=tmp/'test.c'
    c.write_text(firmware())
    base=['-O2','-DCLS_HOST','-DTC_HOST','-ffunction-sections','-fdata-sections','-Imain','-Icomponents/dmc','-Icomponents/dmc/compat','-Icomponents/tama_core']
    targets=[]
    for src in [c,'main/classic_game.c','components/dmc/dmc.cpp','components/dmc/digivice.cpp']:
        cpp=str(src).endswith('.cpp')
        tool=['g++','-std=c++20','-Wno-subobject-linkage'] if cpp else ['cc','-std=gnu17','-Werror=implicit-function-declaration']
        obj=tmp/(Path(src).stem+'.o')
        subprocess.run([*tool,*base,'-c',src,'-o',obj],cwd=root,check=True)
        targets.append(obj)
    subprocess.run(['g++',*targets,'-Wl,--gc-sections','-o',tmp/'test'],cwd=tmp,check=True)
def write(p,word=0x02112D94,size=0x800000,offset=0):
    p.parent.mkdir(parents=True,exist_ok=True)
    with p.open('wb') as f:
        f.truncate(size)
        f.seek(offset)
        f.write(struct.pack('<I',word))
def run(tmp,mode=1,deny=0):
    res=subprocess.check_output([tmp/'test',str(mode),str(deny)],cwd=tmp,text=True)
    rows=[list(map(int,s.split())) for s in res.splitlines()]
    assert len(rows)==3 and all(r[:2]==rows[0][:2] for r in rows),rows
    print(rows)
    return rows[0]
def fresh(tmp):
    sd=tmp/'card'
    if sd.is_dir(): shutil.rmtree(sd)
    for n in ('roms','saves'): (sd/n).mkdir(parents=True)
    return sd
def synthetic(tmp):
    sd=fresh(tmp)
    roms=sd/'roms'
    longname='X'*114+'.bin'
    for i in range(90): (roms/str(i)).mkdir()
    files=[('89/a/b/c/d/e/hello.BiN','MIX',0x02112D94,8,0),('ON/'+longname,'PS',0x024FDFE6,8,4),
           ('_renamed/x','4U',0x024C680A,8,4),('loose.rom','ON',0x49495053,8,0),
           ('MIX/q.bin','ID',0x00C907FA,4,0),('SC/4u.bin','COLOR',0x00C4215E,4,0),
           ('COLOUR TMGC/PS/wrong.bin','IDL',0x024CAA72,8,4)]
    for k,_,vec,size,off in files: write(roms/k,vec,size<<20,off<<20)
    write(sd/'folder/sub/v.BIN')
    write(sd/'elsewhere.bin')
    write(roms/'also/duplicate.bin')
    write(roms/'COLOUR TMGC/MIX/duplicate.bin',0x02112D78)
    write(roms/'locked/locked.bin')
    untouched=[sd/'saves/live.sav',sd/'dlc/s.bin',sd/'update/u.bin',sd/'bios/m.bin',sd/'backup/keep.bin',
               roms/'foo/ignore.bin.bak',sd/'.trash/v.bin',roms/'_more/wait.tmp']
    for p in untouched:write(p)
    write(roms/'fake/4uplus.bin',0,0x400000)
    write(roms/'bad/damage.bin',0x532D5047,0x2000000)
    write(roms/'old/unknown.bin',0xFFAA5500,0x400000)
    write(roms/'old/saved.sav',0x31534C54)
    off=run(tmp,2)
    assert off[2]==0 and (roms/files[0][0]).exists()
    fail=run(tmp,1,1)
    assert fail[2]==0 and fail[4]>=9
    auto=run(tmp)
    assert auto[2:]==[9,1,1,1],auto
    for k,model,*_ in files:
        assert (roms/'COLOUR TMGC'/model/Path(k).name).exists() and not (roms/k).exists(),k
    assert all(p.exists() for p in untouched)
    assert (roms/'COLOUR TMGC/MIX/duplicate.bin').open('rb').read(4)==struct.pack('<I',0x02112D78)
    assert (roms/'also/duplicate.bin').exists() and (roms/'locked/locked.bin').exists()
    for k in ['fake/4uplus.bin','bad/damage.bin','old/unknown.bin','old/saved.sav']:
        assert (roms/k).exists()
    sd=fresh(tmp)
    write(sd/'other/id.BIN',0x02112D94)
    write(sd/'roms/COLOUR TMGC/ID/ID.bin',0x00C907FA,0x400000)
    assert run(tmp)==[1,0,0,1,0,1]
    assert (sd/'other/id.BIN').exists() and (sd/'roms/COLOUR TMGC/ID/ID.bin').exists()
    print('Nested folders, arbitrary names, incorrect destinations, collisions, read-only, OFF, repeat scans OK')
def owned(tmp,args):
    sd=fresh(tmp)
    folders={'DV':'COLOUR DIGIMON/DIGIVICE','DMC':'COLOUR DIGIMON/DMC','PENC':'COLOUR DIGIMON/PENC',
             'VP':'COLOUR VPETS','CD':'CLASSIC DIGIMON','CT':'CLASSIC TMGC','CO':'CLASSIC OTHER'}
    check={}
    for n,s in enumerate(args):
        label,source=s.split('=',1)
        file=sd/'wrong'/'a'/'b'/'c'/('game-%d.BiN'%n)
        file.parent.mkdir(exist_ok=True,parents=True)
        shutil.copyfile(source,file)
        dest=sd/'roms'/folders.get(label,'COLOUR TMGC/'+label)/file.name
        check[dest]=hashlib.sha256(file.read_bytes()).digest()
    r=run(tmp)
    for dest,h in check.items():
        assert dest.exists() and h==hashlib.sha256(dest.read_bytes()).digest(),dest
    assert r[2]==len(check) and r[3:]==[0,0,1]
    print('Private cartridges verified by destination and bytes',len(check))
if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('--owned',nargs='*')
    args=p.parse_args()
    with TemporaryDirectory() as d:
        tmp=Path(d)
        build(tmp)
        synthetic(tmp)
        if args.owned:owned(tmp,args.owned)
