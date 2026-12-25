#!/bin/sh
# build.sh — Makes engine.wasm with zig, which brings all that is needed.
# Get it with: pip install ziglang
# used_by: android/app/build.gradle.kts, android/tests/run.sh
set -e
out="${1:-$(dirname "$0")/build}"; mkdir -p "$out"; out="$(cd "$out" && pwd)"
cd "$(dirname "$0")"
python3 -m ziglang cc -target wasm32-wasi -mexec-model=reactor -O3 -msimd128 -ffast-math \
  -Wall -Wno-unused-parameter -s -o "$out/engine.wasm" engine.c -lm \
  -Wl,--max-memory=4294901760
