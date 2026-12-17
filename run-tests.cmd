@echo off
setlocal
powershell.exe -NoLogo -NoProfile -ExecutionPolicy RemoteSigned -File "%~dp0Tests\Run-Acceptance.ps1" %*
exit /b %errorlevel%
