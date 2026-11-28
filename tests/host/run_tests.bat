@echo off
REM Host test build script for Windows.
REM Uses cmake from PATH (falls back to "python -m cmake") and picks a generator:
REM   - an existing build\ folder keeps the generator it was created with
REM   - otherwise MinGW Makefiles if gcc is on PATH (winget install -e --id BrechtSanders.WinLibs.POSIX.UCRT)
REM   - otherwise CMake's default generator (e.g. Visual Studio)
REM Run it from a normal PowerShell/cmd window, not the ESP-IDF terminal: that one puts an older
REM cmake first on PATH which may not know your Visual Studio version.
REM Usage: run_tests.bat [clean]

setlocal

if "%1"=="clean" (
    if exist build rmdir /s /q build
)

set CMAKE=cmake
where cmake >nul 2>nul
if errorlevel 1 set CMAKE=python -m cmake

set GENERATOR=
if not exist build\CMakeCache.txt (
    where gcc >nul 2>nul
    if not errorlevel 1 set GENERATOR=-G "MinGW Makefiles"
)

%CMAKE% -S . -B build %GENERATOR% -DCMAKE_BUILD_TYPE=Debug
if errorlevel 1 exit /b 1
%CMAKE% --build build --config Debug
if errorlevel 1 exit /b 1

REM Multi-config generators (Visual Studio) put the executable in build\Debug
if exist build\Debug\host_tests.exe (
    build\Debug\host_tests.exe
) else (
    build\host_tests.exe
)
exit /b %ERRORLEVEL%
