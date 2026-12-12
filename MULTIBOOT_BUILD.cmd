@echo off
setlocal EnableExtensions DisableDelayedExpansion
cd /d "%~dp0"
set "RC=1"
set "IDF_TOOLS_PATH=C:\Espressif"
set "IDF_PATH=C:\Espressif\frameworks\esp-idf-v5.5.1"
set "IDF_PYTHON_ENV_PATH=C:\Espressif\python_env\idf5.5_py3.11_env"
set "PY=%IDF_PYTHON_ENV_PATH%\Scripts\python.exe"
set "BUILD=build-lcd154-r04-vintage"
if exist "%BUILD%\build-ok.txt" del /q "%BUILD%\build-ok.txt"
if exist "%BUILD%\build-ok.txt" goto done
if exist "%BUILD%\tamanest_lcd154_full.bin" del /q "%BUILD%\tamanest_lcd154_full.bin"
if exist "%BUILD%\tamanest_lcd154_full.bin" goto done
if exist "%BUILD%\tamanest_lcd154_full.tmp.bin" del /q "%BUILD%\tamanest_lcd154_full.tmp.bin"
if not exist "%IDF_PATH%\export.bat" goto sdkerror
if not exist "%PY%" goto sdkerror
if not exist "main\our_classics\entry.inc" goto projecterror
call "%IDF_PATH%\export.bat"
if errorlevel 1 goto done
cd /d "%~dp0"
"%PY%" "%~dp0r04_controls_fix.py" apply "%CD%"
if errorlevel 1 goto done
rem Restore the LVGL 9.5 assertion header from the known-good configuration.
"%PY%" -c "from pathlib import Path; import re; p=Path('sdkconfig.lcd154'); old=p.read_bytes() if p.exists() else b''; key=b'CONFIG_LV_ASSERT_HANDLER_INCLUDE='; v=key+bytes([34])+b'assert.h'+bytes([34]); new,n=re.subn(rb'(?m)^CONFIG_LV_ASSERT_HANDLER_INCLUDE=[^\r\n]*',v,old); new=new if n else old.rstrip(b'\r\n')+b'\r\n'+v+b'\r\n'; p.write_bytes(new) if new!=old else None; print('LVGL assert header: assert.h')"
if errorlevel 1 goto done
rem Configure explicitly once. Ninja must not re-run CMake in a loop.
echo [1/3] Configuring R04 LCD154...
"%PY%" -u "%IDF_PATH%\tools\idf.py" -B "%BUILD%" -D IDF_TARGET=esp32s3 -D TAMANEST_BOARD=lcd154 -D TAMANEST_OUR_CLASSICS=ON -D SDKCONFIG=sdkconfig.lcd154 -D CMAKE_SUPPRESS_REGENERATION=ON reconfigure
if errorlevel 1 goto done
"%PY%" -c "from pathlib import Path; import sys; p=Path(r'%BUILD%')/'config'/'sdkconfig.h'; expected=b'#define CONFIG_LV_ASSERT_HANDLER_INCLUDE '+bytes([34])+b'assert.h'+bytes([34]); ok=expected in p.read_bytes().splitlines(); print('LVGL configuration OK.' if ok else 'ERROR: LVGL assert header not configured.'); sys.exit(0 if ok else 1)"
if errorlevel 1 goto done
rem Verify the regenerated Ninja manifest before compilation.
"%PY%" -c "from pathlib import Path; import re,sys; p=Path(r'%BUILD%')/'build.ninja'; bad=re.search(r'^build .*?: RERUN_CMAKE\b',p.read_text(encoding='utf-8',errors='replace'),re.M); print('ERROR: automatic CMake regeneration still enabled.' if bad else 'CMake configuration OK.'); sys.exit(1 if bad else 0)"
if errorlevel 1 goto done
echo [2/3] Compiling R04 LCD154...
cmake --build "%BUILD%" --target all
if errorlevel 1 goto done
echo [3/3] Creating ESPConnect full firmware...
if not exist "%BUILD%\flash_args" goto done
pushd "%BUILD%"
"%PY%" -m esptool --chip esp32s3 merge_bin -o tamanest_lcd154_full.tmp.bin @flash_args
set "MERGE_RC=%ERRORLEVEL%"
popd
if not "%MERGE_RC%"=="0" goto done
"%PY%" "%~dp0r04_controls_fix.py" check-merged "%BUILD%"
if errorlevel 1 goto done
"%PY%" -c "from pathlib import Path; from hashlib import sha256; p=Path(r'%BUILD%'); a=p/'tamanest_lcd154.bin'; b=p/'partition_table'/'partition-table.bin'; (p/'build-ok.txt').write_text(sha256(a.read_bytes()).hexdigest()+chr(10)+sha256(b.read_bytes()).hexdigest(),encoding='ascii')"
if errorlevel 1 goto done
set "RC=0"
echo.
echo Build OK: %BUILD%\tamanest_lcd154.bin
echo ESPConnect: %BUILD%\tamanest_lcd154_full.bin at 0x0
goto done
:sdkerror
echo ERROR: ESP-IDF 5.5.1 or Python 3.11 not found in C:\Espressif.
goto done
:projecterror
echo ERROR: Extract these files into the clean R04 project root.
:done
if not "%RC%"=="0" echo Build failed. Nothing flashed.
if /i not "%~1"=="--no-pause" pause
exit /b %RC%
