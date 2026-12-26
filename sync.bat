@echo off
setlocal
cd /d "%~dp0"
set "PYTHONUTF8=1"
if exist "%USERPROFILE%\.platformio\penv\Scripts\python.exe" (
  "%USERPROFILE%\.platformio\penv\Scripts\python.exe" tools\sync.py %*
) else (
  python tools\sync.py %*
)
if errorlevel 1 (
  echo Check the USB cable, Python with pyserial and the SD card, then retry.
  pause
  exit /b 1
)
echo Done.
pause
