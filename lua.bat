@echo off
setlocal
if "%~1"=="" (
  "%~dp0tools\lua\lua.exe"
) else (
  "%~dp0tools\lua\lua.exe" %*
)
