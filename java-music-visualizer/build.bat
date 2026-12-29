@echo off
cd /d %~dp0
if exist out rmdir /s /q out
mkdir out
dir /s /b src\main\java\*.java > %TEMP%\jmv-sources.txt
javac -d out @%TEMP%\jmv-sources.txt || exit /b 1
echo Main-Class: com.ak.musicvisualizer.Main> %TEMP%\jmv-manifest.mf
jar cfm java-music-visualizer.jar %TEMP%\jmv-manifest.mf -C out .
echo Built java-music-visualizer.jar
