#!/usr/bin/env bash
# Build Nebula Particle Simulator (C++17, zero dependencies)
set -euo pipefail
cd "$(dirname "$0")"

CXX="${CXX:-g++}"
if ! command -v "$CXX" >/dev/null 2>&1; then
  if command -v clang++ >/dev/null 2>&1; then
    CXX=clang++
  else
    echo "error: no C++ compiler found (need g++ or clang++, C++17)" >&2
    exit 1
  fi
fi

"$CXX" -std=c++17 -O2 -Wall -Wextra -Wpedantic \
  src/main.cpp src/simulation.cpp src/render.cpp \
  -o particle-sim

echo "Built ./particle-sim with $CXX"
echo "Run:        ./particle-sim --preset fountain --out out/fountain.ppm"
echo "Terminal:   ./particle-sim --preset galaxy --ascii --color"
echo "Self-test:  ./particle-sim --self-test"
