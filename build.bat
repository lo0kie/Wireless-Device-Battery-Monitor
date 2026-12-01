@echo off
rem Builds BatteryHub.exe with MinGW-w64 (g++ and windres on PATH).
rem Every .cpp file in src\ and src\drivers\ is compiled, so a new driver needs no change here.
rem
rem If mingw32-make is available this just runs the Makefile in parallel and incrementally: a full
rem build is 131 translation units, which takes minutes one after another and seconds on all cores.
rem Without make, the one-shot g++ command below still works, but it recompiles everything every time.
setlocal enabledelayedexpansion
cd /d "%~dp0"
set "APP_VERSION=%~1"
if not defined APP_VERSION set "APP_VERSION=1.4.1"
set "APP_CHANNEL=%~2"
if not defined APP_CHANNEL set "APP_CHANNEL=dev"

where mingw32-make >nul 2>nul
if not errorlevel 1 (
    mingw32-make -j%NUMBER_OF_PROCESSORS% VERSION=%APP_VERSION% CHANNEL=%APP_CHANNEL% || exit /b 1
    echo Built BatteryHub.exe
    exit /b 0
)

if not exist build mkdir build
powershell.exe -NoProfile -ExecutionPolicy Bypass -File scripts\generate-version.ps1 -Version "%APP_VERSION%" -Channel "%APP_CHANNEL%" || exit /b 1
rem Build the Vue settings window first; its single HTML file is embedded by app.rc below.
where npm >nul 2>nul
if not errorlevel 1 (
    call npm --prefix web run build || exit /b 1
)
rem Every lang\*.txt is a built-in UI language: joined into one resource, each after an "@file <name>" line.
(for %%f in (lang\*.txt) do (echo @file %%~nf& type "%%f"& echo.)) > build\languages.txt
windres -i res\app.rc -o build\app_res.o --include-dir res --include-dir build || exit /b 1
set SOURCES=
for %%f in (src\*.cpp src\drivers\*.cpp) do set SOURCES=!SOURCES! %%f
g++ -std=c++17 -Os -municode -mwindows -static -s -ffunction-sections -fdata-sections -Wl,--gc-sections ^
    -D_WIN32_WINNT=0x0A00 -DWINVER=0x0A00 -Wall -Wextra -Wpedantic -Wno-missing-field-initializers ^
    !SOURCES! ^
    build\app_res.o -o BatteryHub.exe ^
    -ld2d1 -ldwrite -lhid -lsetupapi -lcfgmgr32 -lole32 -loleaut32 -lcomctl32 -lgdi32 -lruntimeobject -lws2_32 -lwinhttp -lbcrypt -lversion -lbluetoothapis || exit /b 1
echo Built BatteryHub.exe
