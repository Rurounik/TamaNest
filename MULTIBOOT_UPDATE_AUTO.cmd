@echo off
setlocal EnableExtensions DisableDelayedExpansion
cd /d "%~dp0"
set "RC=1"
set "IDF_TOOLS_PATH=C:\Espressif"
set "IDF_PATH=C:\Espressif\frameworks\esp-idf-v5.5.1"
set "IDF_PYTHON_ENV_PATH=C:\Espressif\python_env\idf5.5_py3.11_env"
set "PY=%IDF_PYTHON_ENV_PATH%\Scripts\python.exe"
if not exist "%PY%" goto sdkerror
if not exist "update_auto_161.py" goto missing
set "PYTHONUTF8=1"
"%PY%" -u "%~dp0update_auto_161.py"
set "RC=%ERRORLEVEL%"
goto done
:sdkerror
echo ERROR: ESP-IDF Python not found in C:\Espressif.
goto done
:missing
echo ERROR: Extract the complete ZIP into the project root.
:done
if "%RC%"=="0" (echo Update completed. Check the LCD154 display.) else (echo Update stopped. See UPDATE_AUTO.log if available.)
if /i not "%~1"=="--no-pause" pause
exit /b %RC%
