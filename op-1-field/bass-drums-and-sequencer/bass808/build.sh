#!/usr/bin/env bash
# Builds "clawd 808 bass.pack" with open-field's own tools, in a throwaway copy.
#   bass808/build.sh <open-field checkout> [output file]
# The open-field checkout needs open-xy and its pinned Blackfin toolchain in
# open-xy/ (open-field docs/build.md). open-field's tools only run from inside an
# open-field folder and read sources by paths from its root, so this script makes
# a temporary copy of the checkout, puts this folder in it as bass808/, writes the
# card from recipe.json, builds the pack and copies the card back here.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
of=$(cd "$1" && pwd)
out=${2:-$here/out/clawd 808 bass.pack}
mkdir -p "$(dirname "$out")"
out=$(cd "$(dirname "$out")" && pwd)/$(basename "$out")
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
# open-field's tracked files, then the toolchain parts the tools look for.
git -C "$of" archive HEAD | tar -x -C "$tmp"
mkdir -p "$tmp/open-xy/local"
cp -r "$of/open-xy/tooling" "$tmp/open-xy/tooling"
cp -r "$of/open-xy/local/toolchain" "$tmp/open-xy/local/toolchain"
mkdir "$tmp/bass808"
cp "$here"/bass808.cpp "$here"/bass808_tables.h "$here"/recipe.json "$here"/[a-z]*_*.json "$here"/dirty.json "$here"/endless.json "$here"/../common/*.h "$tmp/bass808/"
cd "$tmp"
python -I tools/pack_build.py card --recipe bass808/recipe.json --out bass808/bass808_card.s
cp bass808/bass808_card.s "$here/bass808_card.s"
rm -f "$out"
python -I tools/pack_build.py build3 --recipe bass808/recipe.json --profile profiles/op1f-1.7.3.json --out "$out"
# Keep the compiled assembly beside the pack, for reading the render loop's cost.
cp build/bass808.cpp.s "$(dirname "$out")/bass808.cpp.s" 2>/dev/null || true
"$tmp/open-xy/local/toolchain/bin/bfin-elf-objdump" -d build/bass808.cpp.o > "$(dirname "$out")/bass808.dis" 2>/dev/null || true
sha256sum "$out"
