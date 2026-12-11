# Build the Go parts of Iskra.
#
#   plugins\go_std.dll   Go standard library exposed to Iskra as go.*
#   dist\iskractl.exe    toolbox written in Go (run/check/eval/repl/bench/fmt)
#
# Usage:
#   powershell -ExecutionPolicy Bypass -File tools\build_go.ps1
#
# Requirements: Go 1.22+ and GCC (w64devkit).  The plugin is a c-shared
# library, so cgo needs a C compiler.  The embedding bindings and iskractl are
# pure Go and do not need cgo.

$ErrorActionPreference = "Stop"
[Console]::OutputEncoding = [Text.Encoding]::UTF8

$Root = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)
Set-Location $Root

function Find-Tool($name, $fallbacks) {
    $cmd = Get-Command $name -ErrorAction SilentlyContinue
    if ($cmd) { return $cmd.Source }
    foreach ($p in $fallbacks) { if (Test-Path $p) { return $p } }
    return $null
}

$Go = Find-Tool "go.exe" @(
    (Join-Path $env:LOCALAPPDATA "go-toolchain\go\bin\go.exe"),
    "C:\Program Files\Go\bin\go.exe"
)
if (-not $Go) {
    throw "Go not found. Install it from https://go.dev/dl/ or set PATH."
}

$Gcc = Find-Tool "gcc.exe" @("C:\Users\nikik\Downloads\w64devkit\bin\gcc.exe")
if (-not $Gcc) {
    throw "GCC not found. The go_std plugin is built with -buildmode=c-shared (cgo)."
}

$GoVersion = & $Go version
Write-Host "==> $GoVersion"
Write-Host "==> CC: $Gcc"

New-Item -ItemType Directory -Force (Join-Path $Root "dist") | Out-Null

# cgo rejects ${SRCDIR} paths that contain spaces, and this repository may be
# located under "Новая папка (3)".  Stage a tiny tree with the same relative
# layout in %TEMP% and build there.
Write-Host "==> Building plugins\go_std.dll"
$Stage = Join-Path $env:TEMP "iskra-go-plugin"
if (Test-Path $Stage) { Remove-Item $Stage -Recurse -Force }
New-Item -ItemType Directory -Force (Join-Path $Stage "plugins\go_std") | Out-Null
New-Item -ItemType Directory -Force (Join-Path $Stage "src") | Out-Null
Copy-Item (Join-Path $Root "plugins\go_std\*") (Join-Path $Stage "plugins\go_std") -Force
Copy-Item (Join-Path $Root "src\value.h") (Join-Path $Stage "src") -Force
Copy-Item (Join-Path $Root "src\plugin.h") (Join-Path $Stage "src") -Force

$env:PATH = "$(Split-Path -Parent $Go);$env:PATH"
$env:CGO_ENABLED = "1"
$env:CC = $Gcc
Push-Location (Join-Path $Stage "plugins\go_std")
try {
    & $Go build -buildmode=c-shared -trimpath -o (Join-Path $Root "plugins\go_std.dll") .
    if ($LASTEXITCODE -ne 0) { throw "go_std plugin build failed" }
} finally {
    Pop-Location
}
Remove-Item (Join-Path $Root "plugins\go_std.h") -Force -ErrorAction SilentlyContinue

# Pure-Go embedding bindings.  iskra_core.dll must be importable by the tests.
Write-Host "==> Testing bindings\go"
$Core = Join-Path $Root "dist\iskra_core.dll"
if (Test-Path $Core) {
    Copy-Item $Core (Join-Path $Root "bindings\go\iskra_core.dll") -Force
}
$env:CGO_ENABLED = "0"
Push-Location (Join-Path $Root "bindings\go")
try {
    & $Go vet ./...
    if ($LASTEXITCODE -ne 0) { throw "go vet failed" }
    & $Go test -count=1 ./...
    if ($LASTEXITCODE -ne 0) { throw "Go bindings tests failed" }
    Write-Host "==> Building dist\iskractl.exe"
    & $Go build -trimpath -ldflags "-s -w" -o (Join-Path $Root "dist\iskractl.exe") ./cmd/iskractl
    if ($LASTEXITCODE -ne 0) { throw "iskractl build failed" }
} finally {
    Pop-Location
}

Write-Host ""
Write-Host "Built:"
Get-Item (Join-Path $Root "plugins\go_std.dll"), (Join-Path $Root "dist\iskractl.exe") |
    Select-Object FullName, Length | Format-Table -AutoSize | Out-String | Write-Host
