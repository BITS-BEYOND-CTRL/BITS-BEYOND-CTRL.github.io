#!/usr/bin/env bash
# Build the Crimson Ray Tracer. Requires a C++17 compiler (g++ by default).
set -euo pipefail
cd "$(dirname "$0")"

CXX="${CXX:-g++}"
"$CXX" -std=c++17 -O2 -Wall -Wextra -Wpedantic -pthread -Iinclude \
    src/main.cpp -o raytracer

echo "Built ./raytracer"
echo "Run:  ./raytracer --self-test"
echo "      ./raytracer --width 640 --samples 32 --output render.ppm"
