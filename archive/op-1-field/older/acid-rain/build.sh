#!/usr/bin/env bash
# Builds "acid rain.pack" with open-field's own tools.
#   pack/build.sh <open-field checkout> [output file]
# The open-field checkout needs open-xy and its Blackfin toolchain in open-xy/
# (open-field docs/build.md). This copies the pack's sources into the checkout
# as acid-rain/ (open-field's tools read sources by paths from its root),
# writes the card from recipe.json and builds the pack.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
of=$(cd "$1" && pwd)
out=${2:-$here/acid rain.pack}
rm -rf "$of/acid-rain" "$of"/build/acid_rain*
mkdir "$of/acid-rain"
cp "$here"/*.h "$here"/*.cpp "$here"/*.json "$of/acid-rain/"
cd "$of"
python -I tools/pack_build.py card --recipe acid-rain/recipe.json --out acid-rain/acid_rain_card.s
cp acid-rain/acid_rain_card.s "$here/acid_rain_card.s"
rm -f "$out"
python -I tools/pack_build.py build3 --recipe acid-rain/recipe.json --profile profiles/op1f-1.7.3.json --out "$out"
