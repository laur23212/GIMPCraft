#!/bin/sh
# run.sh — Tests the interface and the engine in a browser: tests/run.sh [folder for pictures]
# Needs: pip install ziglang playwright onnxruntime numpy pillow && playwright install chromium
set -e
here="$(cd "$(dirname "$0")" && pwd)"; app="$(mktemp -d)"
trap 'rm -rf "$app"' EXIT
sh "$here/../gather.sh" "$app"
[ -z "$1" ] || mkdir -p "$1"
python3 "$here/test_app.py" "$app" $1
python3 "$here/test_people.py" "$app" $1
