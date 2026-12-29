@echo off
rem Build Emerald Snake on Windows (MinGW g++ on PATH). Zero dependencies.
setlocal
cd /d "%~dp0"

g++ -std=c++17 -O2 -Wall -Wextra -Iinclude src\main.cpp -o snake.exe
if errorlevel 1 (
    echo Build failed. Is MinGW g++ installed and on PATH?
    exit /b 1
)

echo Built snake.exe
echo Play:      snake.exe
echo Self-test: snake.exe --self-test
endlocal
