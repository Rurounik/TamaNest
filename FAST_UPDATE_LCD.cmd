@echo off
setlocal EnableExtensions DisableDelayedExpansion
pushd "%~dp0" || exit /b 1
echo [FAST UPDATE] TamaNest - LCD 1.54
call amoled216\iniciar.cmd fast_lcd
set "TN_STATUS=%ERRORLEVEL%"
popd
if not "%TN_NO_PAUSE%"=="1" pause
exit /b %TN_STATUS%
