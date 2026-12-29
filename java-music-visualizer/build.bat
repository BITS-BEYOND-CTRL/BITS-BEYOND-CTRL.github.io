@echo off
cd /d %~dp0
if exist out rmdir /s /q out
mkdir out
dir /s /b src\main\java\*.java > out\sources.txt
javac -d out @out\sources.txt || exit /b 1
echo Main-Class: com.ak.musicvisualizer.Main> out\manifest.mf
jar cfm java-music-visualizer.jar out\manifest.mf -C out .
echo Built java-music-visualizer.jar
