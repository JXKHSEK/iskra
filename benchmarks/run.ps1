# Compile the native benchmarks and compare them with Iskra.
#
#   powershell -ExecutionPolicy Bypass -File benchmarks\run.ps1
#
# The same workload is used everywhere:
#   fib     - recursive fib(30)
#   loop    - 10,000,000 iterations with a dependent modulo
#
# Wall-clock time includes process startup, parsing and compilation for Iskra,
# and process startup for the native binaries.  Reports the best of N runs.

param(
    [int]$Runs = 7
)

$ErrorActionPreference = "Stop"
[Console]::OutputEncoding = [Text.Encoding]::UTF8

$Root = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)
$Here = Join-Path $Root "benchmarks"
$Bin = Join-Path $Here "bin"
New-Item -ItemType Directory -Force $Bin | Out-Null
$Iskra = Join-Path $Root "iskra.exe"

function Find-Tool($name, $fallbacks) {
    $cmd = Get-Command $name -ErrorAction SilentlyContinue
    if ($cmd) { return $cmd.Source }
    foreach ($p in $fallbacks) { if (Test-Path $p) { return $p } }
    return $null
}

$Gcc = Find-Tool "gcc.exe" @("C:\Users\nikik\Downloads\w64devkit\bin\gcc.exe")
$Gxx = Find-Tool "g++.exe" @("C:\Users\nikik\Downloads\w64devkit\bin\g++.exe")
$Rustc = Find-Tool "rustc.exe" @((Join-Path $env:USERPROFILE ".cargo\bin\rustc.exe"))
$Go = Find-Tool "go.exe" @(
    (Join-Path $env:LOCALAPPDATA "go-toolchain\go\bin\go.exe"),
    "C:\Program Files\Go\bin\go.exe"
)

Push-Location $Here
try {
    if ($Gcc) {
        & $Gcc -O2 -s fib.c -o (Join-Path $Bin "fib_c.exe")
        & $Gcc -O2 -s loop.c -o (Join-Path $Bin "loop_c.exe")
        Write-Host "built: C"
    }
    if ($Gxx) {
        & $Gxx -O2 -s -static fib.cpp -o (Join-Path $Bin "fib_cpp.exe")
        & $Gxx -O2 -s -static loop.cpp -o (Join-Path $Bin "loop_cpp.exe")
        Write-Host "built: C++"
    }
    if ($Rustc) {
        & $Rustc -O -C panic=abort fib.rs -o (Join-Path $Bin "fib_rust.exe")
        & $Rustc -O -C panic=abort loop.rs -o (Join-Path $Bin "loop_rust.exe")
        Write-Host "built: Rust"
    }
    if ($Go) {
        $env:CGO_ENABLED = "0"
        $env:PATH = "$(Split-Path -Parent $Go);$env:PATH"
        & $Go build -trimpath -ldflags "-s -w" -o (Join-Path $Bin "fib_go.exe") fib.go
        & $Go build -trimpath -ldflags "-s -w" -o (Join-Path $Bin "loop_go.exe") loop.go
        Write-Host "built: Go"
    }
} finally {
    Pop-Location
}

function Time-Program($label, $exe, $arguments) {
    $best = [double]::MaxValue
    for ($i = 0; $i -lt $Runs; $i++) {
        $sw = [Diagnostics.Stopwatch]::StartNew()
        if ($arguments) { & $exe @arguments | Out-Null } else { & $exe | Out-Null }
        $sw.Stop()
        if ($LASTEXITCODE -ne 0) { throw "$label failed with exit code $LASTEXITCODE" }
        if ($sw.Elapsed.TotalMilliseconds -lt $best) {
            $best = $sw.Elapsed.TotalMilliseconds
        }
    }
    [pscustomobject]@{ Program = $label; BestMs = [math]::Round($best, 2) }
}

$rows = @()
foreach ($bench in @("fib", "loop")) {
    $rows += Time-Program "Iskra  ($bench)" $Iskra @((Join-Path $Here "$bench.isk"))
    if ($Gcc)  { $rows += Time-Program "C      ($bench)" (Join-Path $Bin "${bench}_c.exe")    @() }
    if ($Gxx)  { $rows += Time-Program "C++    ($bench)" (Join-Path $Bin "${bench}_cpp.exe")  @() }
    if ($Rustc){ $rows += Time-Program "Rust   ($bench)" (Join-Path $Bin "${bench}_rust.exe") @() }
    if ($Go)   { $rows += Time-Program "Go     ($bench)" (Join-Path $Bin "${bench}_go.exe")   @() }
}

$rows | Format-Table -AutoSize | Out-String | Write-Host
Write-Host ("Best of {0} runs, milliseconds. Lower is better." -f $Runs)
Write-Host "Iskra numbers include reading, parsing, compiling and running the script."
