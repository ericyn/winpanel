@echo off
rem Builds BatteryMonitor.exe with MinGW-w64 (g++ and windres on PATH).
rem The WinUI history viewer requires the .NET 10 SDK.
setlocal enabledelayedexpansion
cd /d "%~dp0"
if not exist build mkdir build
set "APP_VERSION=%~1"
if not defined APP_VERSION set "APP_VERSION=0.0.0"
set "APP_CHANNEL=%~2"
if not defined APP_CHANNEL set "APP_CHANNEL=dev"
powershell.exe -NoProfile -ExecutionPolicy Bypass -File scripts\generate-version.ps1 -Version "%APP_VERSION%" -Channel "%APP_CHANNEL%" || exit /b 1
windres -i res\app.rc -o build\mouse_res.o --include-dir res --include-dir build || exit /b 1
g++ -std=c++17 -Os -municode -mwindows -static -s -ffunction-sections -fdata-sections -Wl,--gc-sections ^
    -D_WIN32_WINNT=0x0A00 -DWINVER=0x0A00 -Wall -Wno-missing-field-initializers ^
    src\windows\finalmouse_monitor.cpp src\drivers\finalmouse.cpp src\hid.cpp src\battery_history.cpp src\widget.cpp ^
    build\mouse_res.o -o BatteryMonitor.exe ^
    -lhid -lsetupapi -lole32 -loleaut32 -lcomctl32 -lgdi32 -ldwmapi || exit /b 1
dotnet publish src\windows\History\BatteryMonitor.History.csproj -c Release -o History || exit /b 1
echo Built BatteryMonitor.exe and History
