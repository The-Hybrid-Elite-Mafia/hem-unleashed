#!/bin/bash
# Makes the files the scene needs: assets.sh <Filament bin folder> <out folder> <mobile|desktop|all> [python with Blender's bpy]
# The truck and the sky are made by our own scripts, so their finished files lie in scene/made and only change when the scripts do.
set -euo pipefail
here="$(cd "$(dirname "$0")/.." && pwd)"; bin="$1"; out="$2"; what="$3"; py="${4:-}"; mkdir -p "$out"
if [ -n "$py" ]; then
  t="$(mktemp -d)"; mkdir -p "$here/scene/made"; "$py" "$here/model/truck.py" "$here/scene/made/truck.hem3d"; "$py" "$here/model/sky.py" "$t/sky.exr" "$t/plain.exr"
  for k in sky:256 plain:128; do "$bin/cmgen" --quiet --format=ktx --size="${k#*:}" --deploy="$t/${k%:*}" "$t/${k%:*}.exr"; done
  cp "$t/sky/sky_ibl.ktx" "$here/scene/made/sky.ktx"; cp "$t/plain/plain_skybox.ktx" "$here/scene/made/plain.ktx"; rm -rf "$t"
fi
cp "$here"/scene/made/* "$out/"
for m in truck road city glow; do "$bin/matc" -O -p "$what" -a opengl -o "$out/$m.filamat" "$here/scene/materials/$m.mat" & p+=($!); done
for k in "${p[@]}"; do wait "$k"; done
ls -l "$out"
