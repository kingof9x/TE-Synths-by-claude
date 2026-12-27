#!/usr/bin/env bash
# Runs the computer-side tests and writes MIDI files of generated lines.
#   seq/tests/run.sh <open-field checkout>
# Builds acid_seq.cpp for a computer (32-bit, like open-field's own host tests; needs g++-multilib),
# drives its callbacks as the base would, and writes tests/out/*.mid.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
of=$(cd "$1" && pwd)
mkdir -p "$here/out"
g++ -m32 -std=c++11 -O2 -Wall -DOP1F_HOST -I "$of/module" -I "$here/../../common" -o "$here/out/host_test" "$here/host_test.cpp"
"$here/out/host_test" "$here/out"
