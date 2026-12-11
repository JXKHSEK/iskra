# Build release archives for sharing (Google Drive, etc.).
#
#   powershell -ExecutionPolicy Bypass -File tools\make_release.ps1
#
# Output:
#   dist\iskra-src.zip       full source + examples + tests + Android/Rust
#   dist\iskra-windows.zip   ready-to-run Windows build + examples + docs
param(
    [string]$Version = "0.1.0"
)

$ErrorActionPreference = "Stop"
[Console]::OutputEncoding = [Text.Encoding]::UTF8

$Root = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)
$Dist = Join-Path $Root "dist"
$Stage = Join-Path $Dist "stage"
New-Item -ItemType Directory -Force $Dist | Out-Null
if (Test-Path $Stage) { Remove-Item $Stage -Recurse -Force }
New-Item -ItemType Directory -Force $Stage | Out-Null

function Copy-Tree($from, $to, $exclude = @()) {
    if (-not (Test-Path $from)) { return }
    $item = Get-Item $from
    if ($item.PSIsContainer) {
        New-Item -ItemType Directory -Force $to | Out-Null
        Get-ChildItem $from -Force | ForEach-Object {
            if ($exclude -contains $_.Name) { return }
            Copy-Tree $_.FullName (Join-Path $to $_.Name) $exclude
        }
    } else {
        $parent = Split-Path -Parent $to
        if ($parent) { New-Item -ItemType Directory -Force $parent | Out-Null }
        Copy-Item $from $to -Force
    }
}

# --- source archive ---
$SrcStage = Join-Path $Stage "iskra-$Version"
New-Item -ItemType Directory -Force $SrcStage | Out-Null
foreach ($name in @("src", "docs", "examples", "tests", "benchmarks", "modules", "vendor", "android", "rust", "tools", "ide", "plugins", "bindings", "assets")) {
    Copy-Tree (Join-Path $Root $name) (Join-Path $SrcStage $name) @("build", "target", "debug.keystore", "bin")
}
foreach ($file in @("build.bat", "build_apk.bat", "Makefile", "README.md", "README.en.md", "run.bat", "lua.bat", "iskra.exe", "iskra_ide.exe")) {
    $p = Join-Path $Root $file
    if (Test-Path $p) { Copy-Item $p (Join-Path $SrcStage $file) -Force }
}
$Apk = Join-Path $Root "dist\iskra-android.apk"
if (Test-Path $Apk) { Copy-Item $Apk (Join-Path $SrcStage "iskra-android.apk") -Force }
Copy-Item (Join-Path $Root ".gitignore") (Join-Path $SrcStage ".gitignore") -Force -ErrorAction SilentlyContinue

$SrcZip = Join-Path $Dist "iskra-src-$Version.zip"
if (Test-Path $SrcZip) { Remove-Item $SrcZip -Force }
Compress-Archive -Path (Join-Path $SrcStage "*") -DestinationPath $SrcZip -CompressionLevel Optimal
Write-Host "Source archive: $SrcZip"

# --- ready Windows build ---
$WinStage = Join-Path $Stage "iskra-windows-$Version"
New-Item -ItemType Directory -Force $WinStage | Out-Null
Copy-Item (Join-Path $Root "iskra.exe") (Join-Path $WinStage "iskra.exe") -Force
Copy-Item (Join-Path $Root "iskra_ide.exe") (Join-Path $WinStage "iskra_ide.exe") -Force
Copy-Tree (Join-Path $Root "examples") (Join-Path $WinStage "examples")
Copy-Tree (Join-Path $Root "tests") (Join-Path $WinStage "tests")
Copy-Tree (Join-Path $Root "benchmarks") (Join-Path $WinStage "benchmarks") @("bin")
Copy-Tree (Join-Path $Root "modules") (Join-Path $WinStage "modules")
Copy-Tree (Join-Path $Root "docs") (Join-Path $WinStage "docs")
Copy-Tree (Join-Path $Root "plugins") (Join-Path $WinStage "plugins")
Copy-Tree (Join-Path $Root "bindings") (Join-Path $WinStage "bindings")
Copy-Tree (Join-Path $Root "src") (Join-Path $WinStage "src")
Copy-Tree (Join-Path $Root "assets") (Join-Path $WinStage "assets")
$Dist = Join-Path $Root "dist"
foreach ($name in @("iskra_core.dll", "libiskra_core.a", "iskra_jvm.dll", "cpp_embed.exe", "iskractl.exe")) {
    $p = Join-Path $Dist $name
    if (Test-Path $p) { Copy-Item $p (Join-Path $WinStage $name) -Force }
}
Copy-Tree (Join-Path $Root "tools\lua") (Join-Path $WinStage "tools\lua") @("src", "build.ps1")
Copy-Item (Join-Path $Root "README.md") (Join-Path $WinStage "README.md") -Force
Copy-Item (Join-Path $Root "README.en.md") (Join-Path $WinStage "README.en.md") -Force
Copy-Item (Join-Path $Root "run.bat") (Join-Path $WinStage "run.bat") -Force
Copy-Item (Join-Path $Root "lua.bat") (Join-Path $WinStage "lua.bat") -Force
Copy-Item (Join-Path $Root "build_apk.bat") (Join-Path $WinStage "build_apk.bat") -Force
if (Test-Path $Apk) { Copy-Item $Apk (Join-Path $WinStage "iskra-android.apk") -Force }

$WinZip = Join-Path $Dist "iskra-windows-$Version.zip"
if (Test-Path $WinZip) { Remove-Item $WinZip -Force }
Compress-Archive -Path (Join-Path $WinStage "*") -DestinationPath $WinZip -CompressionLevel Optimal
Write-Host "Windows archive: $WinZip"

Remove-Item $Stage -Recurse -Force
Write-Host ""
Get-ChildItem $Dist -Filter *.zip | Select-Object Name, Length, LastWriteTime |
    Format-Table -AutoSize | Out-String | Write-Host
