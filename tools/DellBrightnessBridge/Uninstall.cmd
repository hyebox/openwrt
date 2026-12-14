@echo off
setlocal
net session >nul 2>&1
if not "%errorlevel%"=="0" (
  echo Please right-click Uninstall.cmd and choose Run as administrator.
  pause
  exit /b 1
)
sc.exe stop DellBrightnessBridge
timeout /t 2 /nobreak >nul
sc.exe delete DellBrightnessBridge
echo Dell Brightness Bridge service removed.
pause
