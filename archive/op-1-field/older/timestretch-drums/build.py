# SPDX-License-Identifier: MIT
"""Build timestretch.pack with an open-field checkout's own tools, headers and pinned Blackfin toolchain.

    python -I timestretch/build.py --open-field <path to open-field> [--out <folder>]

open-field's pack tool builds only from inside its own tree, so this copies this folder's sources into
<open-field>/timestretch/ (a scratch copy: it is replaced on every build and never committed anywhere), writes the
card from recipe.json there, builds, checks the pack, and copies `timestretch.pack` and the generated
`timestretch_card.s` back here. It then lists every call the compiled render makes: there must be none (no runtime
helpers for division, 64-bit multiply or float).

The open-field checkout needs its toolchain: `git clone https://github.com/etcetc000/open-xy open-xy` inside it, then
`python open-xy/sdk.py toolchain fetch` (open-field docs/build.md).
"""
import argparse
import os
import re
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
SOURCES = ["timestretch.cpp", "ts_dsp.h", "recipe.json"]


def run(cmd, cwd):
    print("+ " + " ".join(cmd), flush=True)
    subprocess.run(cmd, cwd=cwd, check=True)


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--open-field", required=True, help="an open-field checkout with open-xy/local/toolchain in it")
    p.add_argument("--out", default=HERE, help="where timestretch.pack goes (default: this folder)")
    a = p.parse_args()
    of = os.path.abspath(a.open_field)
    if not os.path.isfile(os.path.join(of, "tools", "pack_build.py")):
        sys.exit("not an open-field checkout: " + of)
    if not os.path.isdir(os.path.join(of, "open-xy", "local", "toolchain", "bin")):
        sys.exit("no toolchain in %s/open-xy/local/toolchain: see open-field docs/build.md" % of)

    stage = os.path.join(of, "timestretch")
    if os.path.isdir(stage):
        shutil.rmtree(stage)
    os.makedirs(stage)
    for name in SOURCES:
        shutil.copy2(os.path.join(HERE, name), os.path.join(stage, name))
    recipe = "timestretch/recipe.json"
    py = [sys.executable, "-I"]
    run(py + ["tools/pack_build.py", "card", "--recipe", recipe, "--out", "timestretch/timestretch_card.s"], of)

    build = os.path.join(of, "build")
    pack = os.path.join(build, "timestretch.pack")
    if os.path.exists(pack):
        os.remove(pack)
    run(py + ["tools/pack_build.py", "build3", "--recipe", recipe, "--profile", "profiles/op1f-1.7.3.json", "--out", pack], of)
    run(py + ["tools/pack_build.py", "check", "--pack", pack], of)

    # The render's calls: the compiler's assembly of timestretch.cpp, the function ts_render to its end.
    asm = os.path.join(build, "timestretch.cpp.s")
    with open(asm, encoding="utf-8", errors="replace") as f:
        text = f.read()
    m = re.search(r"\n_?ts_render:\n(.*?)\n\t\.size\s+_?ts_render", text, re.S)
    if not m:
        sys.exit("ts_render not found in " + asm)
    calls = re.findall(r"\bcall\s+([^;\s]+)|\bjump\.l\s+(_[^;\s]+)", m.group(1), re.I)
    floats = re.findall(r"___(?:div|udiv|mod|umod|mul|add|sub|fix|float|cmp|neg)[a-z0-9]*", m.group(1))
    print("ts_render: %d instructions' lines, calls: %s, runtime helpers: %s"
          % (m.group(1).count("\n"), [c[0] or c[1] for c in calls] or "none", floats or "none"))
    if calls or floats:
        sys.exit("ts_render calls something: the audio thread must call nothing")

    os.makedirs(a.out, exist_ok=True)
    shutil.copy2(pack, os.path.join(a.out, "timestretch.pack"))
    shutil.copy2(os.path.join(stage, "timestretch_card.s"), os.path.join(HERE, "timestretch_card.s"))
    print("wrote " + os.path.join(a.out, "timestretch.pack"))


if __name__ == "__main__":
    main()
