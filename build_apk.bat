@echo off
setlocal
rem Build the Android APK with one command:  build_apk.bat
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0android\build_apk.ps1" %*
if errorlevel 1 (
    echo.
    echo APK build failed.
    exit /b 1
)
echo.
echo APK ready: dist\iskra-android.apk
endlocal
