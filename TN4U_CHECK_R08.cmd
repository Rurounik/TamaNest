@echo off
setlocal EnableExtensions DisableDelayedExpansion
cd /d "%~dp0"
set "PYTHONUTF8=1"
set "PYTHONHOME="
set "PYTHONPATH="
set "PY=%~dp0.wavie-tools\python_env\idf6.1_py3.13_env\Scripts\python.exe"
if defined TAMANEST_TOOLS set "PY=%TAMANEST_TOOLS%\python_env\idf6.1_py3.13_env\Scripts\python.exe"
if exist "%PY%" goto run
if not exist "%~dp0WAVIE_ENV.cmd" goto system
call "%~dp0WAVIE_ENV.cmd" monitor
:system
set "PY=python"
:run
"%PY%" -B -u "%~dp0tn4u_r08_check.py" %*
set "RC=%ERRORLEVEL%"
pause
exit /b %RC%
