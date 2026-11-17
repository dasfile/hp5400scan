@echo off
setlocal
set EXE=%~dp0hp5400scan.exe
if not exist "%EXE%" set EXE=%~dp0build\hp5400scan.exe
if not exist "%EXE%" (
  echo hp5400scan.exe not found next to this script
  pause
  exit /b 1
)
"%EXE%" --doctor --verbose
echo.
pause
