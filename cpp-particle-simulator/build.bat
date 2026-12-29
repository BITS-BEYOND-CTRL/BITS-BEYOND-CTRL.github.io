@echo off
rem Build Nebula Particle Simulator on Windows (C++17, zero dependencies)
rem Needs g++ (MinGW-w64 / MSYS2) or clang++ on PATH.
setlocal
cd /d "%~dp0"

where g++ >nul 2>nul
if %ERRORLEVEL%==0 (
  set CXX=g++
) else (
  where clang++ >nul 2>nul
  if %ERRORLEVEL%==0 (
    set CXX=clang++
  ) else (
    echo error: no C++ compiler found ^(need g++ or clang++, C++17^) 1>&2
    exit /b 1
  )
)

%CXX% -std=c++17 -O2 -Wall -Wextra -Wpedantic src\main.cpp src\simulation.cpp src\render.cpp -o particle-sim.exe
if %ERRORLEVEL% neq 0 exit /b %ERRORLEVEL%

echo Built particle-sim.exe with %CXX%
echo Run:        particle-sim.exe --preset fountain --out out\fountain.ppm
echo Terminal:   particle-sim.exe --preset galaxy --ascii --color
echo Self-test:  particle-sim.exe --self-test
endlocal
