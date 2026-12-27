#!/usr/bin/env bash
# Runs the computer-side test and writes the demo WAV.
#   bass808/tests/run.sh <open-field checkout>
# Builds tests/host_test.cpp (which includes ../bass808.cpp) as a 32-bit program, like
# open-field's own host tests: with g++ -m32 where there is one, else with Microsoft's
# C++ compiler (Visual Studio Build Tools, x86) through msvc.bat. Output goes to
# bass808/out/ (not committed): host_test(.exe) and demo.wav.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
of=$(cd "$1" && pwd)
out="$here/../out"
mkdir -p "$out"
out=$(cd "$out" && pwd)
if command -v g++ >/dev/null 2>&1; then
  g++ -m32 -std=c++11 -O2 -Wall -DOP1F_HOST -I "$of/module" -I "$here/../../common" -o "$out/host_test" "$here/host_test.cpp"
  exe="$out/host_test"
else
  # Through PowerShell, which passes paths with spaces to the batch file intact.
  w() { cygpath -w "$1"; }
  powershell.exe -NoProfile -Command "& '$(w "$here/msvc.bat")' '$(w "$of/module")' '$(w "$here/host_test.cpp")' '$(w "$out/host_test.exe")' '$(w "$out")' '$(w "$here/../../common")'; exit \$LASTEXITCODE"
  exe="$out/host_test.exe"
fi
"$exe" "$out/demo.wav"
