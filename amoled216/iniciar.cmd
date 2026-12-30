@echo off
setlocal EnableExtensions DisableDelayedExpansion
echo.
set "TN_PAINEL=AMOLED 2.16"
if "%~1"=="build" set "TN_PAINEL=AMOLED 2.16 + LCD 1.54"
if "%~2"=="build" set "TN_PAINEL=AMOLED 2.16 + LCD 1.54"
if "%~1"=="fast_lcd" set "TN_PAINEL=LCD 1.54"
if "%~2"=="fast_lcd" set "TN_PAINEL=LCD 1.54"
if "%~1"=="build_lcd" set "TN_PAINEL=LCD 1.54"
if "%~2"=="build_lcd" set "TN_PAINEL=LCD 1.54"
if "%TN_PAINEL%"=="LCD 1.54" (
  echo   Rurounik R87 ^| Waveshare %TN_PAINEL% ^| ESP32-S3
) else if "%TN_PAINEL%"=="AMOLED 2.16" (
  echo   Rurounik R86 ^| Waveshare %TN_PAINEL% ^| ESP32-S3
) else (
  echo   Rurounik R86 AMOLED 2.16 + R87 LCD 1.54 ^| ESP32-S3
)
echo.
if "%~1"=="_idf" goto ativar
if defined IDF_PYTHON_ENV_PATH if exist "%IDF_PYTHON_ENV_PATH%\Scripts\python.exe" set "PATH=%IDF_PYTHON_ENV_PATH%\Scripts;%PATH%"
python.exe -c "import sys; sys.exit(sys.version_info[:2] < (3,10))" >nul 2>&1
if not errorlevel 1 goto python_ok
py.exe -3 -c "import sys; sys.exit(sys.version_info[:2] < (3,10))" >nul 2>&1
if errorlevel 1 goto falta_python
py.exe -3 -B -u amoled216\ambiente.py %1
exit /b %errorlevel%
:python_ok
python.exe -B -u amoled216\ambiente.py %1
exit /b %errorlevel%
:falta_python
echo [ERRO] Precisa de Python 3.10 ou superior no PATH.
echo Instale Python para Windows com "Add Python to PATH" ou use
echo winget install --id Python.Python.3.13 -e
echo Depois abra 00_PREPARAR.cmd novamente.
exit /b 1

:ativar
if not defined TN_FRAMEWORK exit /b 1
if not exist "%TN_FRAMEWORK%\export.bat" exit /b 1
if not "%~2"=="setup" goto exportar
echo [1/2] Preparando ferramentas do ESP-IDF para ESP32-S3...
call "%TN_FRAMEWORK%\install.bat" esp32s3
if errorlevel 1 exit /b 1
:exportar
call "%TN_FRAMEWORK%\export.bat"
if errorlevel 1 goto falhou
if not defined IDF_PYTHON_ENV_PATH goto falhou
if not exist "%IDF_PYTHON_ENV_PATH%\Scripts\python.exe" goto falhou
"%IDF_PYTHON_ENV_PATH%\Scripts\python.exe" -B -u amoled216\tamanest.py %2
exit /b %errorlevel%
:falhou
echo [ERRO] Falha ao ativar ESP-IDF 6.1. Rode 00_PREPARAR.cmd.
exit /b 1
