@echo off
rem Build the control gallery.
rem   build.cmd            -> 32-bit, runs on Windows XP and everything newer
rem   build.cmd x64        -> 64-bit, Vista and newer
setlocal

set ARCH=%1
if "%ARCH%"=="" set ARCH=x86

if /i "%ARCH%"=="x86" (
    set TRIPLE=i686-w64-mingw32
) else if /i "%ARCH%"=="x64" (
    set TRIPLE=x86_64-w64-mingw32
) else (
    echo unknown architecture "%ARCH%" - use x86 or x64
    exit /b 1
)

set BUILD=build\%ARCH%

cmake -G Ninja -S "%~dp0." -B "%~dp0%BUILD%" ^
      -DCMAKE_BUILD_TYPE=Release ^
      -DCMAKE_CXX_COMPILER=%TRIPLE%-clang++ ^
      -DCMAKE_RC_COMPILER=%TRIPLE%-windres || exit /b 1

cmake --build "%~dp0%BUILD%" || exit /b 1

echo.
echo built %~dp0%BUILD%\styletest.exe
