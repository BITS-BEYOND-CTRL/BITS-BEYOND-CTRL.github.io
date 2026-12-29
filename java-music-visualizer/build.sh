#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
rm -rf out && mkdir -p out
find src/main/java -name '*.java' > out/sources.txt
javac -d out @out/sources.txt
printf 'Main-Class: com.ak.musicvisualizer.Main\n' > out/manifest.mf
jar cfm java-music-visualizer.jar out/manifest.mf -C out .
echo "Built java-music-visualizer.jar"
