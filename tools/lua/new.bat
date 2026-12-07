@echo off
setlocal
if "%~1"=="" (
  echo Usage: new.bat my_script.lua
  exit /b 1
)
if exist "%~1" (
  echo File already exists: %~1
  exit /b 1
)
> "%~1" echo -- %~nx1
>> "%~1" echo.
>> "%~1" echo print("Hello, Lua!")
echo Created %~1
start notepad "%~1"
