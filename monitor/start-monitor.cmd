@echo off
setlocal
powershell.exe -NoLogo -NoProfile -ExecutionPolicy Bypass -File "%~dp0start-monitor.ps1" %*
set "MONITOR_EXIT_CODE=%ERRORLEVEL%"
if errorlevel 1 (
    echo Monitor could not start. See the explanation above.
    pause
)
exit /b %MONITOR_EXIT_CODE%
