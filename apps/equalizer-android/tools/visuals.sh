#!/usr/bin/env bash
# HEM Unleashed. GPL-3.0-or-later. Takes the owner's visuals, at one fixed commit, for packing into the app: visuals.sh <folder to fill>
# The looks and their pictures come from the branch `look`. The drawing code does too, until the Player chat's engine/visualizer is there.
set -euo pipefail
COMMIT=fa99890d95bd3a5c80e846a4d71827ae99450eff
TO="$1"; mkdir -p "$TO"
[ "$(cat "$TO/commit" 2>/dev/null)" = "$COMMIT" ] && exit 0
cd "$(git -C "$(dirname "$0")" rev-parse --show-toplevel)"
git cat-file -e "$COMMIT^{commit}" 2>/dev/null || git fetch -q --depth 1 origin "$COMMIT"
rm -rf "$TO/assets" "$TO/cpp"; mkdir -p "$TO/assets/visuals"
git archive "$COMMIT:art/visuals" looks looks.json show.json thumbs | tar -x -C "$TO/assets/visuals"
git archive "$COMMIT:art/visuals" cpp | tar -x -C "$TO"
echo "$COMMIT" > "$TO/commit"
