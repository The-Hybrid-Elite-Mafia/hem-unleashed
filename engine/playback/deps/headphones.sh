#!/usr/bin/env bash
# Packs the headphone corrections of the public AutoEq project (MIT) into one file.   headphones.sh <output file>
set -euo pipefail
HERE="$(cd "$(dirname "$0")/.." && pwd)"
D="${HEM_DEPS_DIR:-$HERE/.deps}/dsp"; T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT
OUT="$(realpath -m "$1")"; mkdir -p "$(dirname "$OUT")"
"${CXX:-g++}" -std=c++23 -O2 -I "$D/include" -I "$D/src" "$D"/src/{headphones,presets,filters}.cpp "$D/tools/pack_headphones.cpp" -o "$T/pack"
bash "$D/tools/fetch_headphones.sh" "$T/list"
"$T/pack" "$T/list/results" "$(cat "$T/list/commit.txt")" "$OUT"
cp "$T/list/LICENSE" "$(dirname "$OUT")/licenses/autoeq-MIT.txt" 2> /dev/null || true
ls -l "$OUT"
