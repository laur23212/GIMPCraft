#!/bin/sh
# build.sh — Makes engine.wasm with zig, which brings all that is needed.
# Get it with: pip install ziglang
# used_by: android/app/build.gradle.kts, android/tests/run.sh
set -e
out="${1:-$(dirname "$0")/build}"; mkdir -p "$out"; out="$(cd "$out" && pwd)"
cd "$(dirname "$0")"
made="$(mktemp -d)"; trap 'rm -rf "$made"' EXIT
# the areas of a face are in the middle of a file that needs all of GIMP
sed -n '/^static const gint mesh_oval/,/^\/\*  Three times the mean/p' ../../app/core/gimpimage-faces.c | sed '$d' > "$made/face-parts.h"
grep -q '^draw_part' "$made/face-parts.h" || { echo "draw_part() is not in gimpimage-faces.c anymore" >&2; exit 1; }
python3 -m ziglang cc -target wasm32-wasi -mexec-model=reactor -O3 -msimd128 -ffast-math \
  -Wall -Wno-unused-parameter -Wno-unused-function -s -Ismall "-I$made" \
  -o "$out/engine.wasm" engine.c people.c fix.c -lm -Wl,--max-memory=4294901760
