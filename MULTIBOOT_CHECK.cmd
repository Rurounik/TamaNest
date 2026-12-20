@echo off
call "%~dp0MULTIBOOT_UPDATE_FAST.cmd" --check
exit /b %ERRORLEVEL%
