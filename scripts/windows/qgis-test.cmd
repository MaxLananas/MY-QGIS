@echo off
setlocal
call "%~dp0env-qgis.cmd"
rem Isolate this experimental build from the user's normal QGIS profiles.
"%~dp0bin\qgis.exe" --profiles-path "%LOCALAPPDATA%\MY-QGIS-test\profiles" %*
exit /b %ERRORLEVEL%
