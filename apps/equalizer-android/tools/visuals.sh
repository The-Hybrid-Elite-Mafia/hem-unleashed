#!/usr/bin/env bash
# HEM Unleashed. GPL-3.0-or-later. Takes the owner's visuals, at one fixed commit, for packing into the app: visuals.sh <folder to fill>
# Looks, pictures and drawing code all come from the Player chat's engine/visualizer.
set -euo pipefail
COMMIT=99dd53fcaef7d215a41f2a18eba0ebc936ef4f85
TO="$1"; mkdir -p "$TO"
[ "$(cat "$TO/commit" 2>/dev/null)" = "$COMMIT" ] && exit 0
cd "$(git -C "$(dirname "$0")" rev-parse --show-toplevel)"
git cat-file -e "$COMMIT^{commit}" 2>/dev/null || git fetch -q --depth 1 origin "$COMMIT"
rm -rf "$TO/assets" "$TO/cpp"; mkdir -p "$TO/assets/visuals" "$TO/cpp"
git archive "$COMMIT:engine/visualizer/show" looks looks.json show.json thumbs | tar -x -C "$TO/assets/visuals"
git archive "$COMMIT:engine/visualizer" include src/visuals.cpp | tar -x -C "$TO/cpp"
echo "$COMMIT" > "$TO/commit"
