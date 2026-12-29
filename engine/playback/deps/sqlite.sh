#!/usr/bin/env bash
# Fetches and checks the SQLite source (public domain). It is compiled with the library itself.
#   deps/sqlite.sh  ->  .deps/sqlite/{sqlite3.c,sqlite3.h}
set -euo pipefail
URL=https://sqlite.org/2026/sqlite-amalgamation-3550000.zip
SHA=c3408626159420e3096ff78825648787eb92e3e1250ecbae1ea096cfeb1fd782
ROOT="${HEM_DEPS_DIR:-$(cd "$(dirname "$0")/.." && pwd)/.deps}"; mkdir -p "$ROOT/dl" "$ROOT/sqlite"
F="$ROOT/dl/sqlite.zip"
echo "$SHA  $F" | sha256sum -c --quiet - >/dev/null 2>&1 || curl -fsSL --retry 4 -o "$F" "$URL"
echo "$SHA  $F" | sha256sum -c --quiet - || { echo "CHECKSUM MISMATCH: $URL"; exit 1; }
unzip -qoj "$F" '*/sqlite3.c' '*/sqlite3.h' -d "$ROOT/sqlite"
echo "sqlite: ok"
