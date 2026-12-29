#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
rm -rf out-test
mkdir -p out-test
find src/main/java src/test/java -name '*.java' > /tmp/file-organizer-test-sources.txt
javac -d out-test @/tmp/file-organizer-test-sources.txt
java -cp out-test com.ak.fileorganizer.OrganizerTest
