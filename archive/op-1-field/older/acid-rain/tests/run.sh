#!/usr/bin/env bash
# Runs the computer-side tests.
#   pack/tests/run.sh <open-field checkout> [<acid-rain checkout> <open-xy checkout>]
# 1. host_test: acid_rain.cpp built for a computer (32-bit, like open-field's own host
#    tests), notes rendered through acid_rain_render; writes tests/out/line.wav.
# 2. compare (when acid-rain and open-xy are given): this port's engine.h against
#    acid-rain's own engine.cpp, block by block, before upsampling.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
of=$(cd "$1" && pwd)
mkdir -p "$here/out"
g++ -m32 -std=c++11 -O2 -Wall -DOP1F_HOST -I "$of/module" -o "$here/out/host_test" "$here/host_test.cpp"
"$here/out/host_test" "$here/out/line.wav"
if [ $# -ge 3 ]; then
  ar=$(cd "$2" && pwd); ox=$(cd "$3" && pwd)
  g++ -std=c++17 -O2 -I "$ar" -I "$ox/sdk/include" -c "$here/compare/orig_tu.cpp" -o "$here/out/orig.o"
  g++ -std=c++11 -O2 -c "$here/compare/port_tu.cpp" -o "$here/out/port.o"
  g++ "$here/compare/main.cpp" "$here/out/orig.o" "$here/out/port.o" -o "$here/out/compare"
  "$here/out/compare"
fi
