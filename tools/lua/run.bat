@echo off
setlocal
if "%~1"=="" (
  echo Usage: run.bat my_script.lua
  exit /b 1
)
"%~dp0lua.exe" %*
