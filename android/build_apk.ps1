# Build the Iskra Android APK (arm64-v8a) with the Android SDK/NDK.
#
# Usage (from the project root):
#   powershell -ExecutionPolicy Bypass -File android\build_apk.ps1
#
# Optional:
#   -SdkRoot C:\Android\Sdk
#   -NdkVersion 26.1.10909125
#   -Api 24
#   -BuildTools 34.0.0
#   -Platform android-34

param(
    [string]$SdkRoot = "C:\Android\Sdk",
    [string]$NdkVersion = "",
    [string]$BuildTools = "34.0.0",
    [string]$Platform = "android-34",
    [int]$Api = 24
)

$ErrorActionPreference = "Stop"
[Console]::OutputEncoding = [Text.Encoding]::UTF8

$Root = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)
$AndroidDir = Join-Path $Root "android"
$BuildDir = Join-Path $AndroidDir "build"
$DistDir = Join-Path $Root "dist"
$JavaDir = Join-Path $AndroidDir "app\src\main\java\com\iskra\app"
$JavaSources = @(Get-ChildItem $JavaDir -Filter *.java | ForEach-Object { $_.FullName })
$Manifest = Join-Path $AndroidDir "app\src\main\AndroidManifest.xml"
$ResDir = Join-Path $AndroidDir "app\src\main\res"

function Find-Ndk {
    if ($NdkVersion -ne "") {
        $p = Join-Path $SdkRoot "ndk\$NdkVersion"
        if (Test-Path $p) { return $p }
        throw "NDK not found at $p"
    }
    $ndkRoot = Join-Path $SdkRoot "ndk"
    if (Test-Path $ndkRoot) {
        $dir = Get-ChildItem $ndkRoot -Directory | Sort-Object Name -Descending | Select-Object -First 1
        if ($dir) { return $dir.FullName }
    }
    throw "No NDK found in $ndkRoot. Install one with: sdkmanager `"ndk;26.1.10909125`""
}

$Ndk = Find-Ndk
$Toolchain = Join-Path $Ndk "toolchains\llvm\prebuilt\windows-x86_64\bin"
$Clang = Join-Path $Toolchain "aarch64-linux-android$Api-clang.cmd"
$AndroidJar = Join-Path $SdkRoot "platforms\$Platform\android.jar"
$Aapt2 = Join-Path $SdkRoot "build-tools\$BuildTools\aapt2.exe"
$D8 = Join-Path $SdkRoot "build-tools\$BuildTools\d8.bat"
$ZipAlign = Join-Path $SdkRoot "build-tools\$BuildTools\zipalign.exe"
$ApkSigner = Join-Path $SdkRoot "build-tools\$BuildTools\apksigner.bat"

foreach ($tool in @($Clang, $AndroidJar, $Aapt2, $D8, $ZipAlign, $ApkSigner)) {
    if (-not (Test-Path $tool)) { throw "Missing tool: $tool" }
}

$Javac = (Get-Command javac.exe -ErrorAction SilentlyContinue)
$Jar = (Get-Command jar.exe -ErrorAction SilentlyContinue)
$KeyTool = (Get-Command keytool.exe -ErrorAction SilentlyContinue)
if (-not $Javac -or -not $Jar -or -not $KeyTool) {
    throw "Java JDK (javac, jar, keytool) not found in PATH."
}
$JavacPath = $Javac.Source
$JarPath = $Jar.Source
$KeyToolPath = $KeyTool.Source

if (Test-Path $BuildDir) { Remove-Item $BuildDir -Recurse -Force }
New-Item -ItemType Directory -Force $BuildDir | Out-Null
New-Item -ItemType Directory -Force $DistDir | Out-Null
New-Item -ItemType Directory -Force (Join-Path $BuildDir "classes") | Out-Null
New-Item -ItemType Directory -Force (Join-Path $BuildDir "dex") | Out-Null
New-Item -ItemType Directory -Force (Join-Path $BuildDir "native\lib\arm64-v8a") | Out-Null
New-Item -ItemType Directory -Force (Join-Path $BuildDir "res") | Out-Null

Write-Host "==> Compiling native interpreter (arm64-v8a)"

$RustLink = @()
$Cargo = Get-Command cargo.exe -ErrorAction SilentlyContinue
$RustUp = Get-Command rustup.exe -ErrorAction SilentlyContinue
if ($Cargo -and $RustUp) {
    $targets = & $RustUp.Source target list --installed 2>$null
    if ($targets -match "aarch64-linux-android") {
        Write-Host "==> Building Rust component (aarch64-linux-android)"
        Push-Location (Join-Path $Root "rust")
        try {
            & $Cargo.Source build --release --target aarch64-linux-android
            if ($LASTEXITCODE -ne 0) { throw "cargo build failed" }
        } finally {
            Pop-Location
        }
        $RustLib = Join-Path $Root "rust\target\aarch64-linux-android\release\libiskra_rust.a"
        if (Test-Path $RustLib) {
            $RustLink = @("-DISKRA_HAVE_RUST", $RustLib)
        } else {
            Write-Host "    Rust library not found, skipping Rust bridge"
        }
    } else {
        Write-Host "    Rust target aarch64-linux-android is not installed, skipping Rust bridge"
        Write-Host "    Install it with: rustup target add aarch64-linux-android"
    }
} else {
    Write-Host "    Rust toolchain not found, skipping Rust bridge"
}

$Sources = @(
    "src\value.c", "src\lexer.c", "src\ast.c", "src\parser.c",
    "src\compiler.c", "src\vm.c", "src\builtins.c", "src\api.c",
    "src\gfx_android.c", "src\audio_android.c", "src\plugin.c",
    "src\rust_bridge.c", "src\lua_bridge.c", "src\builtin_modules.c",
    "src\embed.c", "src\jvm_bridge.c",
    "android\jni\iskra_bridge.c"
) | ForEach-Object { Join-Path $Root $_ }
$Sources += Get-ChildItem (Join-Path $Root "vendor\lua\src") -Filter *.c |
    ForEach-Object { $_.FullName }

$SoPath = Join-Path $BuildDir "native\lib\arm64-v8a\libiskra.so"
& $Clang -std=c11 -O2 -fPIC -shared -DANDROID `
    -ffunction-sections -fdata-sections "-Wl,--gc-sections" `
    "-Wl,-z,max-page-size=16384" "-Wl,-z,common-page-size=16384" -s `
    -I (Join-Path $Root "src") -I (Join-Path $AndroidDir "jni") `
    -I (Join-Path $Root "vendor\lua\src") `
    -I (Join-Path $Root "vendor\raylib_android") `
    $Sources @RustLink -o $SoPath -lm -llog -ldl -landroid -lEGL -lGLESv2
if ($LASTEXITCODE -ne 0) { throw "Native build failed" }

Write-Host "==> Compiling Java"
& $JavacPath -encoding UTF-8 --release 11 `
    -classpath $AndroidJar -d (Join-Path $BuildDir "classes") @JavaSources
if ($LASTEXITCODE -ne 0) { throw "javac failed" }

Write-Host "==> Dexing"
$ClassFiles = Get-ChildItem (Join-Path $BuildDir "classes") -Recurse -Filter *.class |
    ForEach-Object { $_.FullName }
& $D8 --lib $AndroidJar --min-api $Api --output (Join-Path $BuildDir "dex") $ClassFiles
if ($LASTEXITCODE -ne 0) { throw "d8 failed" }

Write-Host "==> Linking resources"
$ResZip = Join-Path $BuildDir "res.zip"
$BaseApk = Join-Path $BuildDir "base.apk"
Push-Location $Root
try {
    & $Aapt2 compile --dir "android\app\src\main\res" -o "android\build\res.zip"
    if ($LASTEXITCODE -ne 0) { throw "aapt2 compile failed" }
    & $Aapt2 link -o "android\build\base.apk" -I $AndroidJar `
        --manifest "android\app\src\main\AndroidManifest.xml" -R "android\build\res.zip" `
        -A "android\app\src\main\assets" `
        --auto-add-overlay --min-sdk-version $Api --target-sdk-version 34
    if ($LASTEXITCODE -ne 0) { throw "aapt2 link failed" }
} finally {
    Pop-Location
}

Write-Host "==> Packing APK"
& $JarPath uf $BaseApk -C (Join-Path $BuildDir "dex") classes.dex
if ($LASTEXITCODE -ne 0) { throw "adding classes.dex failed" }
& $JarPath uf $BaseApk -C (Join-Path $BuildDir "native") lib
if ($LASTEXITCODE -ne 0) { throw "adding native library failed" }

$Aligned = Join-Path $BuildDir "aligned.apk"
& $ZipAlign -f 4 $BaseApk $Aligned
if ($LASTEXITCODE -ne 0) { throw "zipalign failed" }

$Keystore = Join-Path $AndroidDir "debug.keystore"
if (-not (Test-Path $Keystore)) {
    Write-Host "==> Creating debug keystore"
    & $KeyToolPath -genkeypair -keystore $Keystore -alias androiddebugkey `
        -storepass android -keypass android -keyalg RSA -keysize 2048 -validity 10000 `
        -dname "CN=Android Debug,O=Android,C=US"
    if ($LASTEXITCODE -ne 0) { throw "keytool failed" }
}

$OutApk = Join-Path $DistDir "iskra-android.apk"
Write-Host "==> Signing"
& $ApkSigner sign --ks $Keystore --ks-pass pass:android --key-pass pass:android `
    --out $OutApk $Aligned
if ($LASTEXITCODE -ne 0) { throw "apksigner failed" }

Write-Host ""
Write-Host "APK ready: $OutApk"
Get-Item $OutApk | Select-Object Name, Length, LastWriteTime | Format-Table -AutoSize | Out-String | Write-Host
