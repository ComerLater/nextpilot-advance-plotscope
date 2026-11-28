@echo off
rem dev.bat - cmd entry for tools\dev.ps1; bypasses PowerShell ExecutionPolicy.
powershell -ExecutionPolicy Bypass -NoProfile -File "%~dp0dev.ps1" %*
exit /b %ERRORLEVEL%
