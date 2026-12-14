@echo off
setlocal
net session >nul 2>&1
if not "%errorlevel%"=="0" (
  echo Please right-click Install.cmd and choose Run as administrator.
  pause
  exit /b 1
)
set "EXE=%~dp0DellBrightnessBridge.exe"
if not exist "%EXE%" (
  echo DellBrightnessBridge.exe was not found beside this installer.
  pause
  exit /b 1
)
sc.exe stop DellBrightnessBridge >nul 2>&1
sc.exe delete DellBrightnessBridge >nul 2>&1
sc.exe create DellBrightnessBridge binPath= "\"%EXE%"\"" start= auto DisplayName= "Dell Brightness Bridge"
if errorlevel 1 (
  echo Service creation failed.
  pause
  exit /b 1
)
sc.exe description DellBrightnessBridge "Bridges Windows monitor brightness changes to the Dell AIO UART backlight controller."
sc.exe failure DellBrightnessBridge reset= 86400 actions= restart/5000/restart/15000/restart/60000
sc.exe start DellBrightnessBridge
echo.
echo Dell Brightness Bridge installation command completed.
echo Check Event Viewer - Windows Logs - Application for service messages.
pause
