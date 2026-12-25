#!/bin/sh
# run.sh — Tests the interface and the engine in a browser: tests/run.sh [folder for pictures]
# Needs: pip install ziglang playwright onnxruntime numpy pillow && playwright install chromium
set -e
here="$(cd "$(dirname "$0")" && pwd)"; app="$(mktemp -d)"
trap 'rm -rf "$app"' EXIT
sh "$here/../gather.sh" "$app"
shots="$1"; [ -z "$1" ] || { mkdir -p "$1"; shots="$(cd "$1" && pwd)"; }
python3 "$here/test_app.py" "$app" $shots
python3 "$here/test_people.py" "$app" $shots
