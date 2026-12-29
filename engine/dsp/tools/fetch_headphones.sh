#!/usr/bin/env bash
# Gets the text files of the public AutoEq project (MIT license) at one fixed commit.
# Usage: fetch_headphones.sh <empty folder>. Git checks every file against the commit.
set -euo pipefail
commit=7ae0f56d53074872b028649617a22bbb4232feb7
mkdir -p "$1"
cd "$1"
git init -q .
git remote add origin https://github.com/jaakkopasanen/AutoEq
git fetch -q --depth 1 --filter=blob:none origin "$commit"
git sparse-checkout set --no-cone '/LICENSE' '/results/**/* ParametricEQ.txt' '/results/**/* FixedBandEQ.txt'
git checkout -q "$commit"
echo "$commit" > commit.txt
