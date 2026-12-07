# One-time Android SDK/NDK setup for building Iskra APKs.
#
#   powershell -ExecutionPolicy Bypass -File tools\install_android_sdk.ps1
#
# Downloads the command-line tools if needed, accepts licenses, and installs
# platform-tools, android-34, build-tools 34.0.0 and NDK 26.1.10909125.
param(
    [string]$SdkRoot = "C:\Android\Sdk",
    [string]$NdkVersion = "26.1.10909125"
)

$ErrorActionPreference = "Stop"
[Console]::OutputEncoding = [Text.Encoding]::UTF8

$SdkManager = Join-Path $SdkRoot "cmdline-tools\latest\bin\sdkmanager.bat"

if (-not (Test-Path $SdkManager)) {
    Write-Host "==> Downloading Android command-line tools"
    $Zip = Join-Path $env:TEMP "cmdline-tools.zip"
    Invoke-WebRequest -Uri "https://dl.google.com/android/repository/commandlinetools-win-11076708_latest.zip" -OutFile $Zip
    $Tmp = Join-Path $env:TEMP "cmdline-tools-unpack"
    if (Test-Path $Tmp) { Remove-Item $Tmp -Recurse -Force }
    Expand-Archive -Path $Zip -DestinationPath $Tmp -Force
    New-Item -ItemType Directory -Force (Split-Path -Parent $SdkManager) | Out-Null
    if (Test-Path (Join-Path $SdkRoot "cmdline-tools\latest")) {
        Remove-Item (Join-Path $SdkRoot "cmdline-tools\latest") -Recurse -Force
    }
    Move-Item (Join-Path $Tmp "cmdline-tools") (Join-Path $SdkRoot "cmdline-tools\latest")
    Remove-Item $Zip -Force
    Remove-Item $Tmp -Recurse -Force
}

$env:ANDROID_HOME = $SdkRoot
$env:ANDROID_SDK_ROOT = $SdkRoot

Write-Host "==> Accepting licenses"
$answers = (1..40 | ForEach-Object { "y" }) -join "`n"
$answers | & $SdkManager --sdk_root=$SdkRoot --licenses | Out-Host

Write-Host "==> Installing packages"
& $SdkManager --sdk_root=$SdkRoot `
    "platform-tools" "platforms;android-34" "build-tools;34.0.0" "ndk;$NdkVersion"
if ($LASTEXITCODE -ne 0) { throw "sdkmanager failed" }

Write-Host ""
Write-Host "Android SDK ready at $SdkRoot"
Write-Host "Now run: powershell -ExecutionPolicy Bypass -File android\build_apk.ps1 -SdkRoot `"$SdkRoot`""
