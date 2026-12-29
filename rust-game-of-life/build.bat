@echo off
rem Build Ferris Life on Windows. Zero dependencies.
cd /d "%~dp0"
cargo build --release || exit /b 1
copy /Y target\release\game-of-life.exe game-of-life.exe >nul
echo Built game-of-life.exe
echo Play:      game-of-life.exe
echo Self-test: game-of-life.exe --self-test
