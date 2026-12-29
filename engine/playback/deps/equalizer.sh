#!/usr/bin/env bash
# Takes the Equalizer chat's sound engine from its own branch, at one fixed commit, into .deps/dsp.
set -euo pipefail
COMMIT=bb3825e6ee1e5e2a353c10b26f0fc9c19c12a88c
HERE="$(cd "$(dirname "$0")/.." && pwd)"
ROOT="${HEM_DEPS_DIR:-$HERE/.deps}"; mkdir -p "$ROOT"
cd "$(git -C "$HERE" rev-parse --show-toplevel)"
git cat-file -e "$COMMIT^{commit}" 2> /dev/null || git fetch -q --depth=1 origin "$COMMIT"
rm -rf "$ROOT/dsp"; mkdir -p "$ROOT/dsp"
git archive "$COMMIT:engine/dsp" CMakeLists.txt include src tools | tar -x -C "$ROOT/dsp"
echo "equalizer engine: ok ($COMMIT)"
