@echo off
setlocal EnableExtensions DisableDelayedExpansion
cd /d "%~dp0"
set "RC=1"
call "%~dp0WAVIE_ENV.cmd" flash
if errorlevel 1 goto done
python -u "%~dp0update_auto_amoled.py"
set "RC=%ERRORLEVEL%"
:done
if not "%RC%"=="0" echo Operation stopped. Check messages above.
if /i not "%~1"=="--no-pause" pause
exit /b %RC%
