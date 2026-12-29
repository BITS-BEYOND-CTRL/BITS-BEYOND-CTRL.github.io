#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
rm -rf out && mkdir -p out
find src/main/java -name '*.java' > /tmp/jmv-sources.txt
javac -d out @/tmp/jmv-sources.txt
printf 'Main-Class: com.ak.musicvisualizer.Main\n' > /tmp/jmv-manifest.mf
jar cfm java-music-visualizer.jar /tmp/jmv-manifest.mf -C out .
echo "Built java-music-visualizer.jar"
