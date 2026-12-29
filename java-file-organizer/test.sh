#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
rm -rf out-test
mkdir -p out-test
find src/main/java src/test/java -name '*.java' > out-test/sources.txt
javac -d out-test @out-test/sources.txt
java -cp out-test com.ak.fileorganizer.OrganizerTest
