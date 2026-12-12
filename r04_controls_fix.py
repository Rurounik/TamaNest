"""Minimal, repeatable changes to the existing R04 sources; no source rollback."""
from pathlib import Path
import sys, re, os, struct


def change(s, old, new, label):
    if s.count(new) == 1:
        return s
    if s.count(old) != 1:
        raise ValueError(f'{label}: expected exactly one matching original block')
    return s.replace(old, new, 1)


def patch_runtime(s):
    def c(old,new,label):
        nonlocal s
        s=change(s,old,new,label)
    c('static bool cl_sensor_worker(const cl_session *g){return cl_case_tap(g)||g->game==5;}', '''static bool cl_sensor_worker(const cl_session *g){return cl_case_tap(g)||g->game==5;}
/* The five sensor-equipped Epson ROMs need their real native A+C/A+B pins.
 * A+B+C is now the optional manual sensor contact (no guest button bits). */
static bool cl_native_chords(int game){return game==0||game==2||game==3||game==4||game==5;}
static uint8_t cl_native_key_mask(unsigned k){return (uint8_t)(((k&1)<<2)|(k&2)|((k&4)>>2));}''','native helpers')
    c('const bool tap=sensor&&(stable&5)==5;', 'const bool tap=sensor&&stable==7;', 'worker manual tap')
    c('g->keys=g->input_paused?0:(cl_map_phys(stable,yas)|touch);','g->keys=g->input_paused?0:((cl_native_chords(g->game)?(tap?0:cl_native_key_mask(stable)):cl_map_phys(stable,yas))|touch);','worker native keys')
    c('/* Case-tap held by physical A+C is still a direct original pin. */','/* Manual A+B+C is a direct original case-contact pin. */','worker comment')
    c('bool tap=cl_games[game].tap&&(k&5)==5;', 'bool tap=cl_games[game].tap&&(cl_native_chords(game)?k==7:(k&5)==5);','UI manual tap')
    # Slow path Genjintch already maps every non-tap key combination to native pins.
    # C alone opens host menu, never A+C or B+C on the five requested models.
    c('if((k&4)&&!tap&&!dm_busy){','if((cl_native_chords(game)?k==4:(k&4)!=0)&&!tap&&!dm_busy){','quick menu chord')
    c('    while(!leave&&!s_power_req){\n        keys_poll();int64_t now=', '    s_vintage_native_chords=cl_native_chords(game);\n    while(!leave&&!s_power_req){\n        keys_poll();int64_t now=', 'session power guard')
    c('    cl_pm_end();\n    ESP_LOGI(TAG,"[CLASSIC_EXIT_STAGE] stop %s",cl_games[game].slug);','    s_vintage_native_chords=false;\n    cl_pm_end();\n    ESP_LOGI(TAG,"[CLASSIC_EXIT_STAGE] stop %s",cl_games[game].slug);','session guard release')
    return s


def patch_main(s):
    s=change(s,'static volatile bool s_vintage_active;','static volatile bool s_vintage_active;\nstatic bool s_vintage_native_chords; /* scoped to the five Epson sensor games */','native session flag')
    s=change(s,'if (s_vintage_active && s_pmm_b_hold_inhibit && (raw & 2)) { b_t0 = 0; b_done = true; }','if (s_vintage_active && (raw & 2) && (s_pmm_b_hold_inhibit ||\n            (s_vintage_native_chords && s_emu_running && !s_vlcd_direct && (raw & 5)))) { b_t0 = 0; b_done = true; }','host B power hold guard')
    return s


def patch_bsp(s):
    # Scale the final duty, including any previous board-specific multiplier.
    a=s.index('esp_err_t bsp_display_brightness_set(int pct)'); b=s.index('int bsp_display_brightness_get(void)',a)
    block=s[a:b]
    old='    ledc_set_duty(BL_MODE, BL_CH, duty);'
    new='''    /* Preserve the current curve except at the six requested menu levels. */
    if (pct == 10 || pct == 20 || pct == 30) duty = (duty + 1u) / 3u;
    else if (pct == 40 || pct == 50 || pct == 60) duty = (duty + 1u) / 2u;
    ledc_set_duty(BL_MODE, BL_CH, duty);'''
    return s[:a]+change(block,old,new,'LCD154 final PWM')+s[b:]


def patch_motion(s):
    return change(s,'[CLASSIC_IMU] not detected; A+C remains available','[CLASSIC_IMU] not detected; manual sensor chord available','sensor log')


def apply(root):
    edits=[('main/our_classics/classic_runtime.inc',patch_runtime),('main/main.c',patch_main),('bsp/esp32_s3_touch_lcd_1_54/esp32_s3_touch_lcd_1_54.c',patch_bsp),('main/our_classics/classic_motion.h',patch_motion)]
    ready=[]
    # Validate ALL source anchors before modifying any file. Preserve CRLF/LF.
    for name,fn in edits:
        p=root/name; old=p.read_bytes(); s=old.decode('utf-8'); new=fn(s.replace('\r\n','\n'))
        if b'\r\n' in old: new=new.replace('\n','\r\n')
        ready.append((p,old,new.encode('utf-8')))
    for p,old,new in ready:
        if new!=old:
            tmp=p.with_name(p.name+'.r04tmp'); tmp.write_bytes(new); os.replace(tmp,p)
            print('Updated:',p.relative_to(root))
        else: print('Already updated:',p.relative_to(root))


def check_merged(build):
    path=build/'tamanest_lcd154_full.tmp.bin'; merged=path.read_bytes()
    boot=(build/'bootloader/bootloader.bin').read_bytes(); part=(build/'partition_table/partition-table.bin').read_bytes(); app=(build/'tamanest_lcd154.bin').read_bytes()
    if not (24<=len(boot)<=0x8000 and boot[0]==0xe9 and boot[12:14]==b'\x09\x00' and merged[:2]==boot[:2] and merged[12:14]==boot[12:14]): raise ValueError('Invalid ESP32-S3 bootloader')
    if not (len(part) in (0xc00,0x1000) and merged[0x8000:0x8000+len(part)]==part): raise ValueError('Partition table not at 0x8000')
    if not (256<=len(app)<=0x300000 and app[0]==0xe9 and app[12:14]==b'\x09\x00' and app[80:112].split(b'\0',1)[0]==b'tamanest_lcd154' and merged[0x10000:0x10000+len(app)]==app): raise ValueError('LCD154 application not at 0x10000')
    entries={}
    for pos in range(0,len(part),32):
        if part[pos:pos+2]!=b'\xaa\x50':break
        _,typ,sub,off,size,label,flags=struct.unpack_from('<HBBII16sI',part,pos)
        entries[label.rstrip(b'\0').decode()]=(typ,sub,off,size)
    if entries.get('ota_0')!=(0,16,0x10000,0x300000) or entries.get('otadata')!=(1,0,0x610000,0x2000): raise ValueError('Unexpected R04 partition layout')
    if len(merged)>0x1000000: raise ValueError('Merged image exceeds 16 MiB')
    # Include blank OTA selector even if the build's flash_args omitted it.
    # This ensures that ESPConnect does not boot an older ota_1 app.
    merged=merged.ljust(0x612000,b'\xff')
    if merged[0x610000:0x612000]!=b'\xff'*0x2000: raise ValueError('OTA selector is not blank; refusing ambiguous boot image')
    path.write_bytes(merged); dest=build/'tamanest_lcd154_full.bin'; os.replace(path,dest)
    print(f'ESPConnect image verified: {dest} ({len(merged)} bytes), flash address 0x0')


if __name__=='__main__':
    try:
        if sys.argv[1]=='apply': apply(Path(sys.argv[2] if len(sys.argv)>2 else '.').resolve())
        elif sys.argv[1]=='check-merged': check_merged(Path(sys.argv[2]))
        else: raise ValueError('Unknown operation')
    except Exception as e:
        print('ERROR:',e,file=sys.stderr);sys.exit(1)
