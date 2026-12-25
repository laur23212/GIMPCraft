#!/bin/sh
# gather.sh — Puts all that the app shows into one folder: gather.sh <folder>
# The fonts, pictures and formulas are the ones of the desktop, not copies of them.
# used_by: app/build.gradle.kts, tests/run.sh
set -e
here="$(cd "$(dirname "$0")" && pwd)"; root="$here/.."; to="$1"
rm -rf "$to"; mkdir -p "$to/fonts" "$to/pictures"
cp "$here"/web/*.* "$to/"
cp "$here"/web/fonts/* "$root"/design-templates/fonts/* "$to/fonts/"
cp "$root/branding/hicolor/gimp192x192.png" "$to/logo.png"
n=0; for f in "$root"/branding/splashes/*.jpg; do cp "$f" "$to/pictures/$n.jpg"; n=$((n + 1)); done
cp "$root/COPYING" "$to/COPYING.txt"
cp "$here/NOTES.md" "$to/news.txt"; cp "$here/NOTES-ro.md" "$to/news-ro.txt"
"$here/engine/build.sh" "$to"
