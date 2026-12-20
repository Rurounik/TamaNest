@echo off
rem Called by MULTIBOOT commands only; do not use the old fork environment.
cd /d "%~dp0"
set "IDF_PATH="
set "IDF_PYTHON_ENV_PATH="
set "ESP_IDF_VERSION="
set "IDF_TARGET="
set "IDF_COMPONENT_MANAGER="
set "SDKCONFIG="
set "SDKCONFIG_DEFAULTS="
set "PYTHONPATH="
set "PYTHONHOME="
set "VIRTUAL_ENV="
if defined TAMANEST_TOOLS (set "IDF_TOOLS_PATH=%TAMANEST_TOOLS%") else (set "IDF_TOOLS_PATH=%~dp0.wavie-tools")
if defined TAMANEST_SDK (set "SDK=%TAMANEST_SDK%") else (set "SDK=%~dp0.wavie-sdk")
set "PYTHONUTF8=1"
if /i "%~1"=="build" (
    if not exist "%SDK%\export.bat" goto install
    call "%SDK%\export.bat"
    if errorlevel 1 goto install
    exit /b 0
)
if not exist "%SDK%\export.bat" goto missing
call "%SDK%\export.bat"
exit /b %ERRORLEVEL%
:install
where git >nul 2>&1 || goto missing
where python >nul 2>&1 || goto missing
if exist "%SDK%\.git" goto sdkready
if exist "%SDK%" goto missing
git -c core.autocrlf=false clone --branch v6.1 --recursive https://github.com/espressif/esp-idf.git "%SDK%" || exit /b 1
:sdkready
pushd "%SDK%" || exit /b 1
git checkout --detach v6.1 || goto failed
git submodule update --init --recursive || goto failed
call install.bat esp32s3
if errorlevel 1 goto failed
call export.bat
if errorlevel 1 goto failed
popd
exit /b 0
:failed
popd
exit /b 1
:missing
echo Official SDK missing. Install Git and Python, then run MULTIBOOT_BUILD.cmd.
exit /b 1
