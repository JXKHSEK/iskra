# Rebuild the standalone Lua 5.4.8 interpreter in tools/lua.
# Usage: powershell -ExecutionPolicy Bypass -File tools\lua\build.ps1

$ErrorActionPreference = "Stop"
[Console]::OutputEncoding = [Text.Encoding]::UTF8

$Here = Split-Path -Parent $MyInvocation.MyCommand.Path
$Src = Join-Path $Here "src"
$Gcc = "C:\Users\nikik\Downloads\w64devkit\bin\gcc.exe"
if (-not (Test-Path $Gcc)) { $Gcc = "gcc" }

$All = @(Get-ChildItem $Src -Filter *.c | ForEach-Object { $_.FullName })
$LuaFiles = @($All | Where-Object { (Split-Path $_ -Leaf) -ne "luac.c" })
$LuacFiles = @($All | Where-Object { (Split-Path $_ -Leaf) -ne "lua.c" })

& $Gcc -std=c11 -O2 -I $Src @LuaFiles -o (Join-Path $Here "lua.exe") -lm
if ($LASTEXITCODE -ne 0) { throw "lua.exe build failed" }

& $Gcc -std=c11 -O2 -I $Src @LuacFiles -o (Join-Path $Here "luac.exe") -lm
if ($LASTEXITCODE -ne 0) { throw "luac.exe build failed" }

Write-Host "Built tools\lua\lua.exe and tools\lua\luac.exe"
