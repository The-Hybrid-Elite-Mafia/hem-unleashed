#!/usr/bin/env bash
# HEM Unleashed. GPL-3.0-or-later. Takes the owner's visuals, at one fixed commit, for packing into the app: visuals.sh <folder to fill>
# The looks come from branch look. The drawing code is the Player chat's engine/visualizer, with what is new in look's own copy since OLD merged in,
# until the player has that itself: then all of it comes from one commit of the player's again.
set -euo pipefail
LOOK=dd853fc175006b8fd259431b38fddcaf604aa816 OLD=fa99890d95bd3a5c80e846a4d71827ae99450eff PLAYER=99dd53fcaef7d215a41f2a18eba0ebc936ef4f85
TO="$1"; mkdir -p "$TO"
KEY="$LOOK $OLD $PLAYER $(sha256sum < "$0")"
[ "$(cat "$TO/commit" 2>/dev/null)" = "$KEY" ] && exit 0
cd "$(git -C "$(dirname "$0")" rev-parse --show-toplevel)"
for c in $LOOK $OLD $PLAYER; do git cat-file -e "$c^{commit}" 2>/dev/null || git fetch -q --depth 1 origin "$c"; done
rm -rf "$TO/assets" "$TO/cpp"; mkdir -p "$TO/assets/visuals" "$TO/cpp"
git archive "$LOOK:art/visuals" looks looks.json show.json thumbs | tar -x -C "$TO/assets/visuals"
git archive "$PLAYER:engine/visualizer" include src/visuals.cpp | tar -x -C "$TO/cpp"
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
CPP="$TO/cpp/src/visuals.cpp"
for f in "$CPP" "$TO/cpp/include/hem/visualizer/visuals.h"; do
  git show "$OLD:art/visuals/cpp/$(basename "$f")" > "$T/old"; git show "$LOOK:art/visuals/cpp/$(basename "$f")" > "$T/new"
  git merge-file -q --theirs "$f" "$T/old" "$T/new"
done
# Both changed the line that moves the clock: look's groove is in, the player's calm mode goes back into it.
sed -i 's/^    time_ += std::clamp(dt, 0., .1) \* m.speed \* std::max/    if (calm_) fade_ = 0;\n    time_ += std::clamp(dt, 0., .1) * m.speed * (calm_ ? 1 \/ 3. : 1) * std::max/' "$CPP"
grep -q 'm.speed \* (calm_ ? 1 / 3. : 1) \* std::max(.3f, 1 + std::min(m.shake, 2.f) \* h.rush)' "$CPP" || { echo "the clock line is not what it was" >&2; exit 1; }
echo "$KEY" > "$TO/commit"
