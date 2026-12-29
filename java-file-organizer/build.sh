#!/usr/bin/env bash
# Build Java File Organizer (JDK 17+, no dependencies)
set -euo pipefail
cd "$(dirname "$0")"
rm -rf out
mkdir -p out
find src/main/java -name '*.java' > /tmp/file-organizer-sources.txt
javac -d out @/tmp/file-organizer-sources.txt
echo "Main-Class: com.ak.fileorganizer.Main" > out/MANIFEST.MF
jar cfm file-organizer.jar out/MANIFEST.MF -C out .
echo "Built file-organizer.jar"
echo "Run GUI:      java -jar file-organizer.jar"
echo "Run preview:  java -jar file-organizer.jar preview ~/Downloads"
