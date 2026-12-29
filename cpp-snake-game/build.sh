#!/usr/bin/env bash
# Build Emerald Snake (Linux / macOS / Git Bash). Zero dependencies.
set -euo pipefail
cd "$(dirname "$0")"

CXX="${CXX:-g++}"
"$CXX" -std=c++17 -O2 -Wall -Wextra -Iinclude src/main.cpp -o snake

echo "Built ./snake"
echo "Play:      ./snake"
echo "Self-test: ./snake --self-test"
