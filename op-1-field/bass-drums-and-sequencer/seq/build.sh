#!/usr/bin/env bash
# Builds "clawd acid seq.pack" with open-field's own tools.
#   seq/build.sh <open-field checkout> [output file]
# The open-field checkout needs open-xy and its Blackfin toolchain in open-xy/
# (open-field docs/build.md). This copies the pack's sources into the checkout
# as acid-seq/ (open-field's tools read sources by paths from its root),
# writes the card from recipe.json and builds the pack.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
of=$(cd "$1" && pwd)
out=${2:-$here/clawd acid seq.pack}
rm -rf "$of/acid-seq" "$of"/build/acid_seq*
mkdir "$of/acid-seq"
cp "$here"/*.h "$here"/*.cpp "$here"/*.json "$here"/../common/*.h "$of/acid-seq/"
cd "$of"
python -I tools/pack_build.py card --recipe acid-seq/recipe.json --out acid-seq/acid_seq_card.s
cp acid-seq/acid_seq_card.s "$here/acid_seq_card.s"
rm -f "$out"
python -I tools/pack_build.py build3 --recipe acid-seq/recipe.json --profile profiles/op1f-1.7.3.json --out "$out"
