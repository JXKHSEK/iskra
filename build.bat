@echo off
setlocal
set GCC=C:\Users\nikik\Downloads\w64devkit\bin\gcc.exe
if not exist "%GCC%" set GCC=gcc

set RUSTLIB=rust\target\x86_64-pc-windows-gnu\release\libiskra_rust.a
set RUSTFLAGS=
if exist "%RUSTLIB%" set RUSTFLAGS=-DISKRA_HAVE_RUST "%RUSTLIB%"

"%GCC%" -std=c11 -O2 -Wall -Wextra -Isrc -Ivendor\raylib -Ivendor\lua\src ^
  src\value.c src\lexer.c src\ast.c src\parser.c src\compiler.c ^
  src\vm.c src\builtins.c src\gfx.c src\audio_win.c src\plugin.c src\rust_bridge.c src\api.c src\embed.c ^
  src\lua_bridge.c src\builtin_modules.c src\main.c vendor\lua\src\*.c ^
  %RUSTFLAGS% ^
  -Lvendor\raylib -lraylib -lopengl32 -lgdi32 -lwinmm -lshell32 -lm ^
  -s -o iskra.exe

if errorlevel 1 (
  echo Build failed.
  exit /b 1
)
echo Built iskra.exe

echo Building Iskra IDE...
"%GCC%" -std=c11 -O2 -Wall -Wextra -municode -Iide ide\main.c ^
  -o iskra_ide.exe -lcomdlg32 -lgdi32 -luser32 -lshell32 -s

if errorlevel 1 (
  echo IDE build failed.
  exit /b 1
)
echo Built iskra_ide.exe
