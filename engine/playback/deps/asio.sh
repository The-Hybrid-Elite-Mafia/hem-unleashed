#!/usr/bin/env bash
# Fetches the ASIO SDK (GPLv3 option) straight from Steinberg and checks it. Never commit it.
#   deps/asio.sh <folder>   ->  <folder>/ASIOSDK
set -euo pipefail
D="${1:?folder}"; source "$(cd "$(dirname "$0")" && pwd)/versions.sh"
[ -d "$D/ASIOSDK/common" ] && exit 0
mkdir -p "$D"; curl -fsSL --retry 4 -o "$D/asio.zip" "$ASIO_URL"
echo "$ASIO_SHA  $D/asio.zip" | sha256sum -c -
unzip -q "$D/asio.zip" -d "$D/x"
F="$(dirname "$(find "$D/x" -path '*common/iasiodrv.h' | head -1)")"
mv "$(dirname "$F")" "$D/ASIOSDK"; rm -rf "$D/x"
