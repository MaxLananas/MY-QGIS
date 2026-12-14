@echo off
setlocal
call "%~dp0env-qgis.cmd"
set "QT_QPA_PLATFORM=offscreen"
"%~dp0bin\python.exe" %*
exit /b %ERRORLEVEL%
