# Compile the Kotlin bindings and run the Kotlin demo.
#
# Needs the JVM native library first: tools\build_jvm.ps1
# and a Kotlin compiler (kotlinc). Set KOTLIN_HOME or put kotlinc on PATH,
# or unpack kotlin-compiler-*.zip into %TEMP%\kotlinc.
#
# Usage: powershell -ExecutionPolicy Bypass -File tools\build_kotlin.ps1

$ErrorActionPreference = "Stop"
[Console]::OutputEncoding = [Text.Encoding]::UTF8

$Root = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)
Set-Location $Root

$Kotlinc = $null
if ($env:KOTLIN_HOME) {
    $candidate = Join-Path $env:KOTLIN_HOME "bin\kotlinc.bat"
    if (Test-Path $candidate) { $Kotlinc = $candidate }
}
if (-not $Kotlinc) {
    $candidate = Join-Path $env:TEMP "kotlinc\bin\kotlinc.bat"
    if (Test-Path $candidate) { $Kotlinc = $candidate }
}
if (-not $Kotlinc) {
    $command = Get-Command kotlinc -ErrorAction SilentlyContinue
    if ($command) { $Kotlinc = $command.Source }
}
if (-not $Kotlinc) {
    throw "kotlinc not found. Install the Kotlin compiler or set KOTLIN_HOME."
}

$Jdk = $env:JAVA_HOME
if (-not $Jdk -or -not (Test-Path (Join-Path $Jdk "bin\java.exe"))) {
    $Jdk = "C:\Program Files\Eclipse Adoptium\jdk-25.0.5.10002-hotspot"
}
if (-not (Test-Path (Join-Path $Jdk "bin\java.exe"))) { throw "JDK not found. Set JAVA_HOME." }

$OutDir = Join-Path $Root "build\kotlin"
New-Item -ItemType Directory -Force $OutDir | Out-Null
$Jar = Join-Path $OutDir "iskra-kotlin-demo.jar"

$Sources = @()
$Sources += Get-ChildItem (Join-Path $Root "bindings\kotlin\src") -Recurse -Filter *.kt |
    Sort-Object FullName | ForEach-Object { $_.FullName }
$Sources += Get-ChildItem (Join-Path $Root "bindings\kotlin\demo") -Filter *.kt |
    Sort-Object FullName | ForEach-Object { $_.FullName }

Write-Host "==> Compiling Kotlin (kotlinc: $Kotlinc)"
& $Kotlinc -include-runtime -d $Jar @Sources
if ($LASTEXITCODE -ne 0) { throw "kotlinc failed" }

$Java = Join-Path $Jdk "bin\java.exe"
$LibPath = Join-Path $Root "dist"

Write-Host "==> Running Kotlin binding tests"
& $Java --enable-native-access=ALL-UNNAMED "-Djava.library.path=$LibPath" -cp $Jar IskraTestKt
if ($LASTEXITCODE -ne 0) { throw "Kotlin tests failed" }

Write-Host "==> Running Kotlin demo"
& $Java --enable-native-access=ALL-UNNAMED "-Djava.library.path=$LibPath" -cp $Jar DemoKt
if ($LASTEXITCODE -ne 0) { throw "Kotlin demo failed" }

Write-Host "Kotlin bindings OK: $Jar"
