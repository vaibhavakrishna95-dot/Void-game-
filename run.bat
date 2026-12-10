@echo off
cd /d "%~dp0"
if not exist "build\VoidPulseOLED.exe" (
    call build.bat || exit /b 1
)
start "" "build\VoidPulseOLED.exe"
