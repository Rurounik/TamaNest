@echo off
setlocal EnableExtensions DisableDelayedExpansion
cd /d "%~dp0"
set "RC=1"
set "PY=C:\Espressif\python_env\idf5.5_py3.11_env\Scripts\python.exe"
set "BUILD=build-lcd154-r04-vintage"
set "BOOT=%BUILD%\bootloader\bootloader.bin"
set "PART=%BUILD%\partition_table\partition-table.bin"
set "APP=%BUILD%\tamanest_lcd154.bin"
set "OTA=%TEMP%\TamaNest_OTA_%RANDOM%_%RANDOM%.bin"
set "PYTHONUTF8=1"
echo TamaNest R04 LCD154 - Full erase + clean reinstall
echo Baud: 2000000 - No build - FULL FLASH ERASE
if not exist "%PY%" goto sdkerror
if not exist "%BOOT%" goto missing
if not exist "%PART%" goto missing
if not exist "%APP%" goto missing
rem Check the exact official 16MB partition layout before writing anything.
"%PY%" -c "import pathlib,struct,hashlib,sys; t=pathlib.Path(sys.argv[1]).read_bytes(); a=pathlib.Path(sys.argv[2]).read_bytes(); expected=[('nvs',1,2,0x9000,0x6000,0),('phy_init',1,1,0xf000,0x1000,0),('ota_0',0,16,0x10000,0x300000,0),('ota_1',0,17,0x310000,0x300000,0),('otadata',1,0,0x610000,0x2000,0),('rom_cache',1,64,0x620000,0x9e0000,0)]; entries=b''.join(struct.pack('<HBBII16sI',0x50aa,k,s,o,n,l.encode(),f) for l,k,s,o,n,f in expected); marker=bytes.fromhex('ebeb')+b'\xff'*14+hashlib.md5(entries).digest(); ok=len(t) in (0xc00,0x1000) and t.startswith(entries+marker) and all(v==255 for v in t[len(entries)+32:]) and 256<=len(a)<=0x300000 and a[0]==0xe9 and a[12:14]==b'\x09\x00' and a[32:36]==bytes.fromhex('3254cdab') and a[80:112].split(b'\0',1)[0]==b'tamanest_lcd154'; print('Partition layout and app header OK' if ok else 'ERROR: incompatible partition table or LCD154 firmware'); sys.exit(0 if ok else 1)" "%PART%" "%APP%"
if errorlevel 1 goto done
rem Verify bootloader before allowing a destructive erase.
"%PY%" -c "import pathlib,sys; b=pathlib.Path(sys.argv[1]).read_bytes(); ok=24<=len(b)<=0x8000 and b[0]==0xe9 and b[12:14]==bytes.fromhex('0900'); print('Bootloader header OK' if ok else 'ERROR: incompatible ESP32-S3 bootloader'); sys.exit(0 if ok else 1)" "%BOOT%"
if errorlevel 1 goto done
set "PORT=%~1"
if defined PORT goto portready
for /f "delims=" %%P in ('%PY% -c "from serial.tools import list_ports; p=[x.device for x in list_ports.comports() if (x.vid,x.pid)==(0x303a,0x1001)]; print(p[0] if len(p)==1 else str())"') do set "PORT=%%P"
:portready
if not defined PORT goto porterror
echo Port: %PORT%
rem Check 16MB flash before changing partitions.
"%PY%" -m esptool --chip esp32s3 --port "%PORT%" --baud 115200 --after no_reset flash_id > "%OTA%.log" 2>&1
set "CHECK_RC=%ERRORLEVEL%"
type "%OTA%.log"
if not "%CHECK_RC%"=="0" goto done
findstr /i /c:"Detected flash size: 16MB" "%OTA%.log" >nul
if errorlevel 1 goto sizeerror
rem Blank OTA selection: bootloader selects ota_0 (the new application).
"%PY%" -c "import pathlib,sys; pathlib.Path(sys.argv[1]).write_bytes(b'\xff'*0x2000)" "%OTA%"
if errorlevel 1 goto done
echo.
echo WARNING: All internal flash data, including NVS and both OTA slots, will be erased.
echo The microSD card is not affected.
choice /c SN /n /m "Erase flash on %PORT% and reinstall firmware? [S/N]: "
if not "%ERRORLEVEL%"=="1" goto cancelled
echo [1/2] Erasing entire flash...
"%PY%" -m esptool --chip esp32s3 --port "%PORT%" --baud 2000000 --before default_reset --after no_reset erase_flash
if errorlevel 1 goto done
echo [2/2] Writing bootloader, partition table, firmware, and OTA selection...
"%PY%" -m esptool --chip esp32s3 --port "%PORT%" --baud 2000000 --before default_reset --after hard_reset write_flash --flash_mode keep --flash_freq keep --flash_size keep 0x0 "%BOOT%" 0x8000 "%PART%" 0x10000 "%APP%" 0x610000 "%OTA%"
if errorlevel 1 goto done
set "RC=0"
echo SUCCESS: flash erased and clean firmware installed. Device reset.
goto done
:sdkerror
echo ERROR: ESP-IDF Python not found in C:\Espressif.
goto done
:missing
echo ERROR: Existing bootloader, firmware or partition table not found in %BUILD%.
goto done
:porterror
echo ERROR: Connect one LCD154 device and close ESPConnect or serial monitors.
echo Alternatively run MULTIBOOT_FULL_ERASE_UPDATE.cmd COM5 with the correct port.
goto done
:sizeerror
echo ERROR: Expected 16MB flash. No partition or firmware writes performed.
goto done
:cancelled
set "RC=0"
echo Cancelled. No flash erase performed.
goto done
:done
if exist "%OTA%" del /q "%OTA%"
if exist "%OTA%.log" del /q "%OTA%.log"
if not "%RC%"=="0" echo Operation failed. Check the error above before retrying.
pause
exit /b %RC%
