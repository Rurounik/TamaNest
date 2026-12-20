@echo off
setlocal EnableExtensions DisableDelayedExpansion
cd /d "%~dp0"
set "RC=1"
set "CHECK="
set "NOPAUSE="
:args
if "%~1"=="" goto start
if /i "%~1"=="--check" (
    set "CHECK=--check"
) else if /i "%~1"=="--no-pause" (
    set "NOPAUSE=1"
) else (
    echo Unknown argument: %~1
    goto done
)
shift
goto args
:start
set "PYTHONUTF8=1"
set "PYTHONHOME="
set "PYTHONPATH="
set "PY=%~dp0.wavie-tools\python_env\idf6.1_py3.13_env\Scripts\python.exe"
if defined TAMANEST_TOOLS set "PY=%TAMANEST_TOOLS%\python_env\idf6.1_py3.13_env\Scripts\python.exe"
if exist "%PY%" goto run
call "%~dp0WAVIE_ENV.cmd" flash
if errorlevel 1 goto done
set "PY=python"
:run
"%PY%" -u "%~dp0update_fast_amoled.py" %CHECK%
set "RC=%ERRORLEVEL%"
:done
if not "%RC%"=="0" echo Operation stopped. Check messages above.
if not defined NOPAUSE pause
exit /b %RC%
