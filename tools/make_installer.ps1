# Build a single-file Windows installer for Iskra.
# Usage: powershell -ExecutionPolicy Bypass -File tools\make_installer.ps1

$ErrorActionPreference = "Stop"
[Console]::OutputEncoding = [Text.Encoding]::UTF8

$Root = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)
$SevenZip = "C:\Program Files\7-Zip\7z.exe"
$Sfx = "C:\Program Files\7-Zip\7z.sfx"
if (-not (Test-Path $SevenZip)) { throw "7-Zip not found at $SevenZip" }
if (-not (Test-Path $Sfx)) { throw "7z.sfx not found at $Sfx" }

# Build the installer UI stub when it is missing or newer sources exist.
$Gcc = "C:\Users\nikik\Downloads\w64devkit\bin\gcc.exe"
if (-not (Test-Path $Gcc)) { $Gcc = "gcc" }
$Windres = "C:\Users\nikik\Downloads\w64devkit\bin\windres.exe"
if (-not (Test-Path $Windres)) { $Windres = "windres" }
$SetupExe = Join-Path $Root "IskraSetup.exe"
$SetupSource = Join-Path $Root "setup.c"
$NeedsBuild = -not (Test-Path $SetupExe)
if (-not $NeedsBuild) {
    $NeedsBuild = (Get-Item $SetupSource).LastWriteTime -gt (Get-Item $SetupExe).LastWriteTime
}
if ($NeedsBuild) {
    Write-Host "==> Building IskraSetup.exe"
    New-Item -ItemType Directory -Force (Join-Path $Root "build") | Out-Null
    $IconObj = Join-Path $Root "build\iskra_icon.o"
    $IconRc = Join-Path $Root "assets\iskra.rc"
    if ((Test-Path $IconRc) -and (Test-Path $Windres)) {
        & $Windres $IconRc -O coff -o $IconObj
    }
    $LinkArgs = @("-std=c11", "-O2", "-municode", $SetupSource)
    if (Test-Path $IconObj) { $LinkArgs += $IconObj }
    $LinkArgs += @("-o", $SetupExe, "-lole32", "-loleaut32", "-luuid",
        "-lshell32", "-lgdi32", "-luser32", "-s")
    & $Gcc @LinkArgs
    if ($LASTEXITCODE -ne 0) { throw "IskraSetup.exe build failed" }
}

$Version = "0.1.0"
$Out = Join-Path $Root "dist\IskraSetup-$Version.exe"
$Stage = Join-Path $env:TEMP "iskra_sfx_stage"

if (Test-Path $Stage) { Remove-Item $Stage -Recurse -Force }
New-Item -ItemType Directory -Force $Stage | Out-Null

function Copy-Tree($from, $to, $excludeDirs = @()) {
    if (-not (Test-Path $from)) { return }
    New-Item -ItemType Directory -Force $to | Out-Null
    Get-ChildItem $from -Force | ForEach-Object {
        if ($_.PSIsContainer) {
            if ($excludeDirs -contains $_.Name) { return }
            Copy-Tree $_.FullName (Join-Path $to $_.Name) $excludeDirs
        } else {
            Copy-Item $_.FullName (Join-Path $to $_.Name) -Force
        }
    }
}

# Installer executable
Copy-Item (Join-Path $Root "IskraSetup.exe") (Join-Path $Stage "IskraSetup.exe") -Force

# Payload
$Files = Join-Path $Stage "files"
New-Item -ItemType Directory -Force $Files | Out-Null

Copy-Item (Join-Path $Root "iskra.exe") (Join-Path $Files "iskra.exe") -Force
Copy-Item (Join-Path $Root "iskra_ide.exe") (Join-Path $Files "iskra_ide.exe") -Force
Copy-Item (Join-Path $Root "lua.bat") (Join-Path $Files "lua.bat") -Force
Copy-Item (Join-Path $Root "run.bat") (Join-Path $Files "run.bat") -Force
Copy-Item (Join-Path $Root "README.md") (Join-Path $Files "README.md") -Force
Copy-Item (Join-Path $Root "README.en.md") (Join-Path $Files "README.en.md") -Force

Copy-Tree (Join-Path $Root "modules") (Join-Path $Files "modules")
Copy-Tree (Join-Path $Root "examples") (Join-Path $Files "examples")
Copy-Tree (Join-Path $Root "benchmarks") (Join-Path $Files "benchmarks") @("bin")
Copy-Tree (Join-Path $Root "docs") (Join-Path $Files "docs")
Copy-Tree (Join-Path $Root "src") (Join-Path $Files "src")
Copy-Tree (Join-Path $Root "bindings") (Join-Path $Files "bindings")
Copy-Tree (Join-Path $Root "plugins") (Join-Path $Files "plugins")
Copy-Tree (Join-Path $Root "tools\lua") (Join-Path $Files "tools\lua") @("src")

# C++ and JVM/Kotlin runtime libraries
$Dist = Join-Path $Root "dist"
foreach ($name in @("iskra_core.dll", "libiskra_core.a", "iskra_jvm.dll", "cpp_embed.exe", "iskractl.exe")) {
    $p = Join-Path $Dist $name
    if (Test-Path $p) { Copy-Item $p (Join-Path $Files $name) -Force }
}
foreach ($name in @("build_cpp.ps1", "build_go.ps1", "build_jvm.ps1", "build_kotlin.ps1")) {
    $p = Join-Path $Root "tools\$name"
    if (Test-Path $p) {
        New-Item -ItemType Directory -Force (Join-Path $Files "tools") | Out-Null
        Copy-Item $p (Join-Path $Files "tools\$name") -Force
    }
}

# SFX config
$Config = @"
;!@Install@!UTF-8!
Title="Iskra $Version"
BeginPrompt="Install Iskra $Version?"
RunProgram="IskraSetup.exe"
GUIMode="2"
;!@InstallEnd@!
"@
[IO.File]::WriteAllText((Join-Path $Stage "config.txt"), $Config, (New-Object Text.UTF8Encoding($false)))

if (Test-Path $Out) { Remove-Item $Out -Force }
New-Item -ItemType Directory -Force (Split-Path $Out) | Out-Null

# Give the SFX module the Iskra spark. This must happen before packing:
# editing resources of a self-extracting archive would drop its appended payload.
$SetIcon = Join-Path $Root "tools\set_exe_icon.py"
$Ico = Join-Path $Root "assets\icon\iskra.ico"
$SfxWithIcon = Join-Path $env:TEMP "iskra_sfx_icon.sfx"
Copy-Item $Sfx $SfxWithIcon -Force
if ((Test-Path $SetIcon) -and (Test-Path $Ico)) {
    & python $SetIcon $SfxWithIcon $Ico
    if ($LASTEXITCODE -ne 0) { throw "icon injection failed" }
}

Push-Location $Stage
try {
    & $SevenZip a -t7z -mx=9 "-sfx$SfxWithIcon" $Out "*" | Out-Null
    if ($LASTEXITCODE -ne 0) { throw "7-Zip failed with code $LASTEXITCODE" }
} finally {
    Pop-Location
}
Remove-Item $SfxWithIcon -Force -ErrorAction SilentlyContinue

$size = (Get-Item $Out).Length
Write-Host ("Built {0} ({1:N0} KB)" -f $Out, ($size / 1KB))
