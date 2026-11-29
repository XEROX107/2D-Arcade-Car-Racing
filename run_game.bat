@echo off
cd /d "%~dp0"

set PATH=C:\msys64\ucrt64\bin;%PATH%

echo ====================================
echo   TURBO RUSH - NEON STREET RACING
echo ====================================

echo.
echo Compiling game...

g++ main.cpp -o turbo_rush.exe -IC:/msys64/ucrt64/include -LC:/msys64/ucrt64/lib -lraylib -lopengl32 -lgdi32 -lwinmm

if errorlevel 1 (
    echo.
    echo Compilation failed!
    pause
    exit /b 1
)

echo.
echo Starting game...

turbo_rush.exe

pause