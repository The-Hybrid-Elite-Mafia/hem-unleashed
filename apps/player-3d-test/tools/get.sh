#!/bin/bash
# Fetches Filament 1.82.0 (Apache 2.0) as its makers release it.   get.sh <out folder>
# out/filament: headers and libraries for the phone. out/scene: what goes into the app: scene/made, finished by tools/assets.sh.
set -euo pipefail
here="$(cd "$(dirname "$0")/.." && pwd)"; out="$1"; v=1.82.0; at="https://github.com/google/filament/releases/download/v$v"; mkdir -p "$out"
take() { # take <file> <sha256>
  [ -s "$out/$1" ] || curl -fsSL --retry 4 -o "$out/$1" "$at/$1"
  echo "$(sha256sum "$out/$1" | cut -d' ' -f1) $1 $(stat -c %s "$out/$1")"
  [ "$2" = "$(sha256sum "$out/$1" | cut -d' ' -f1)" ] || { echo "WRONG CHECKSUM for $1"; exit 1; }
}
take "filament-v$v-android-native.tgz" 21104c2071ac7f1261d247d162ad1f350cb7e298a24c725c0ecbac640093315e
rm -rf "$out/filament" && mkdir -p "$out/x" && tar xzf "$out/filament-v$v-android-native.tgz" -C "$out/x" && mv "$out/x/filament" "$out/filament" && rmdir "$out/x"
rm -rf "$out/scene" && cp -r "$here/scene/made" "$out/scene"
