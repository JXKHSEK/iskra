# Build the C++ building blocks:
#   dist\iskra_core.dll  - the interpreter as a shared library
#   dist\libiskra_core.a - import library for MinGW
#   dist\cpp_embed.exe   - the C++ embedding example
#   plugins\cpp_std.dll  - the C++ standard plugin
#
# Usage: powershell -ExecutionPolicy Bypass -File tools\build_cpp.ps1

$ErrorActionPreference = "Stop"
[Console]::OutputEncoding = [Text.Encoding]::UTF8

$Root = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)
Set-Location $Root

$Gcc = "C:\Users\nikik\Downloads\w64devkit\bin\gcc.exe"
$Gxx = "C:\Users\nikik\Downloads\w64devkit\bin\g++.exe"
if (-not (Test-Path $Gcc)) { $Gcc = "gcc" }
if (-not (Test-Path $Gxx)) { $Gxx = "g++" }

New-Item -ItemType Directory -Force (Join-Path $Root "dist") | Out-Null

$RustLib = Join-Path $Root "rust\target\x86_64-pc-windows-gnu\release\libiskra_rust.a"
$RustFlags = @()
if (Test-Path $RustLib) { $RustFlags = @("-DISKRA_HAVE_RUST", $RustLib) }

$Sources = @(
    "src\value.c", "src\lexer.c", "src\ast.c", "src\parser.c", "src\compiler.c",
    "src\vm.c", "src\builtins.c", "src\gfx.c", "src\audio_win.c", "src\plugin.c",
    "src\rust_bridge.c", "src\lua_bridge.c", "src\builtin_modules.c", "src\api.c",
    "src\embed.c"
) | ForEach-Object { Join-Path $Root $_ }
$Sources += Get-ChildItem (Join-Path $Root "vendor\lua\src") -Filter *.c |
    ForEach-Object { $_.FullName }

$Dll = Join-Path $Root "dist\iskra_core.dll"
$Implib = Join-Path $Root "dist\libiskra_core.a"

Write-Host "==> Building iskra_core.dll"
& $Gcc -std=c11 -O2 -shared -Isrc -Ivendor\raylib -Ivendor\lua\src `
    @Sources @RustFlags `
    -Lvendor\raylib -lraylib -lopengl32 -lgdi32 -lwinmm -lshell32 -lm `
    "-Wl,--out-implib,$Implib" "-Wl,--export-all-symbols" `
    -o $Dll
if ($LASTEXITCODE -ne 0) { throw "iskra_core.dll build failed" }

Write-Host "==> Building cpp_embed.exe"
$DistDir = Join-Path $Root "dist"
$EmbedExe = Join-Path $DistDir "cpp_embed.exe"
& $Gxx -std=c++17 -O2 -Isrc examples\cpp_embed.cpp `
    "-L$DistDir" -liskra_core -o $EmbedExe
if ($LASTEXITCODE -ne 0) { throw "cpp_embed.exe build failed" }

Write-Host "==> Building cpp_std.dll"
& $Gxx -std=c++17 -O2 -shared -static-libgcc -static-libstdc++ -Isrc `
    plugins\cpp_std.cpp -o (Join-Path $Root "plugins\cpp_std.dll")
if ($LASTEXITCODE -ne 0) { throw "cpp_std.dll build failed" }

Write-Host "==> Building cpp_algo.dll"
& $Gxx -std=c++17 -O2 -shared -static-libgcc -static-libstdc++ -Isrc `
    plugins\cpp_algo.cpp -o (Join-Path $Root "plugins\cpp_algo.dll")
if ($LASTEXITCODE -ne 0) { throw "cpp_algo.dll build failed" }

Write-Host "Built: dist\iskra_core.dll, dist\cpp_embed.exe, plugins\cpp_std.dll, plugins\cpp_algo.dll"
