@echo off
cd /d %~dp0
if exist out rmdir /s /q out
mkdir out
dir /s /b src\main\java\*.java > out\sources.txt
javac -d out @out\sources.txt || exit /b 1
echo Main-Class: com.ak.fileorganizer.Main> out\MANIFEST.MF
jar cfm file-organizer.jar out\MANIFEST.MF -C out .
echo Built file-organizer.jar
echo Run GUI:      java -jar file-organizer.jar
echo Run preview:  java -jar file-organizer.jar preview %USERPROFILE%\Downloads
