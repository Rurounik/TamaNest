@echo off
setlocal EnableExtensions DisableDelayedExpansion
cd /d "%~dp0"
call "%~dp0MULTIBOOT_BUILD.cmd" --no-pause
set "RC=%ERRORLEVEL%"
if not "%RC%"=="0" goto failed
call "%~dp0MULTIBOOT_UPDATE_AUTO.cmd" --no-pause
set "RC=%ERRORLEVEL%"
goto done
:failed
echo Build failed. Flash was not started.
:done
pause
exit /b %RC%
