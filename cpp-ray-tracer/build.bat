@echo off
rem Build the Crimson Ray Tracer on Windows (requires g++ / MinGW-w64 on PATH).
setlocal
cd /d "%~dp0"

g++ -std=c++17 -O2 -Wall -Wextra -Wpedantic -pthread -Iinclude src\main.cpp -o raytracer.exe
if errorlevel 1 (
    echo Build failed. Is g++ ^(MinGW-w64^) installed and on PATH?
    exit /b 1
)

echo Built raytracer.exe
echo Run:  raytracer.exe --self-test
echo       raytracer.exe --width 640 --samples 32 --output render.ppm
endlocal
