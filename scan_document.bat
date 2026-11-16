@echo off
setlocal
set EXE=%~dp0hp5400scan.exe
if not exist "%EXE%" set EXE=%~dp0build\hp5400scan.exe
if not exist "%EXE%" (
  echo hp5400scan.exe not found
  pause
  exit /b 1
)
if not exist "%~dp0scans" mkdir "%~dp0scans"
"%EXE%" --scan --dpi 300 --mode color --area 0,0,216,297 --output "%~dp0scans\document_%RANDOM%.png" --verbose
pause
