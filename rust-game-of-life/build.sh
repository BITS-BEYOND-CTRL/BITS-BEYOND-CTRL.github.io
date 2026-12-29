#!/usr/bin/env bash
# Build Ferris Life (Linux / macOS / Git Bash). Zero dependencies.
set -euo pipefail
cd "$(dirname "$0")"

cargo build --release
cp target/release/game-of-life ./game-of-life

echo "Built ./game-of-life"
echo "Play:      ./game-of-life"
echo "Self-test: ./game-of-life --self-test"
