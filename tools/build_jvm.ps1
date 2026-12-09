# Build the JVM/Kotlin native library and run the Java smoke test.
#
# Usage: powershell -ExecutionPolicy Bypass -File tools\build_jvm.ps1
#
# Result: dist\iskra_jvm.dll (System.loadLibrary("iskra_jvm"))

$ErrorActionPreference = "Stop"
[Console]::OutputEncoding = [Text.Encoding]::UTF8

$Root = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)
Set-Location $Root

$Gcc = "C:\Users\nikik\Downloads\w64devkit\bin\gcc.exe"
if (-not (Test-Path $Gcc)) { $Gcc = "gcc" }

$Jdk = $env:JAVA_HOME
if (-not $Jdk -or -not (Test-Path (Join-Path $Jdk "include\jni.h"))) {
    $Candidates = @(
        "C:\Program Files\Eclipse Adoptium\jdk-25.0.5.10002-hotspot",
        "C:\Program Files\Java\jdk-21",
        "C:\Program Files\Java\jdk-17"
    )
    foreach ($candidate in $Candidates) {
        if (Test-Path (Join-Path $candidate "include\jni.h")) { $Jdk = $candidate; break }
    }
}
if (-not $Jdk -or -not (Test-Path (Join-Path $Jdk "include\jni.h"))) {
    throw "JDK with jni.h not found. Set JAVA_HOME."
}

$RustLib = Join-Path $Root "rust\target\x86_64-pc-windows-gnu\release\libiskra_rust.a"
$RustFlags = @()
if (Test-Path $RustLib) { $RustFlags = @("-DISKRA_HAVE_RUST", $RustLib) }

$Sources = @(
    "src\value.c", "src\lexer.c", "src\ast.c", "src\parser.c", "src\compiler.c",
    "src\vm.c", "src\builtins.c", "src\gfx.c", "src\audio_win.c", "src\plugin.c",
    "src\rust_bridge.c", "src\lua_bridge.c", "src\builtin_modules.c", "src\api.c",
    "src\embed.c", "src\jvm_bridge.c"
) | ForEach-Object { Join-Path $Root $_ }
$Sources += Get-ChildItem (Join-Path $Root "vendor\lua\src") -Filter *.c |
    ForEach-Object { $_.FullName }

New-Item -ItemType Directory -Force (Join-Path $Root "dist") | Out-Null

Write-Host "==> Building iskra_jvm.dll (JDK: $Jdk)"
& $Gcc -std=c11 -O2 -shared -Isrc -Ivendor\raylib -Ivendor\lua\src `
    "-I$(Join-Path $Jdk 'include')" "-I$(Join-Path $Jdk 'include\win32')" `
    @Sources @RustFlags `
    -Lvendor\raylib -lraylib -lopengl32 -lgdi32 -lwinmm -lshell32 -lm `
    -o (Join-Path $Root "dist\iskra_jvm.dll")
if ($LASTEXITCODE -ne 0) { throw "iskra_jvm.dll build failed" }

Write-Host "==> Compiling Java bindings"
$Classes = Join-Path $Root "build\jvm"
if (Test-Path $Classes) { Remove-Item $Classes -Recurse -Force }
New-Item -ItemType Directory -Force $Classes | Out-Null

$JavaSources = @(
    (Join-Path $Root "bindings\java\src\org\iskra\IskraNative.java"),
    (Join-Path $Root "bindings\java\src\org\iskra\Iskra.java"),
    (Join-Path $Root "bindings\java\Demo.java")
)
& (Join-Path $Jdk "bin\javac.exe") -encoding UTF-8 -d $Classes @JavaSources
if ($LASTEXITCODE -ne 0) { throw "javac failed" }

Write-Host "==> Running demo"
& (Join-Path $Jdk "bin\java.exe") "-Djava.library.path=$(Join-Path $Root 'dist')" -cp $Classes Demo
if ($LASTEXITCODE -ne 0) { throw "Java demo failed" }

Write-Host "JVM bindings OK: dist\iskra_jvm.dll"
