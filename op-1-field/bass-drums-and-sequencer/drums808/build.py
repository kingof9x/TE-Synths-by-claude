# SPDX-License-Identifier: MIT
"""Build "clawd 808 drums.pack" with an open-field checkout's own tools, headers and pinned Blackfin toolchain.

    python -I drums808/build.py --open-field <path to open-field> [--out <folder>]

open-field's pack tool builds only from inside its own tree, so this makes a scratch copy of the open-field checkout
in the system's temp folder (everything but .git and build outputs; open-xy, which is large, is linked rather than
copied), puts this folder's sources in it as drums808/, writes the card from recipe.json, builds and checks the pack,
and copies the pack and the generated drums808_card.s back here. Your open-field checkout is never changed.

It then reads the compiled render (the compiler's assembly of drums808.cpp) and fails if it calls anything: the audio
thread must call nothing, and no runtime helper (division, 64-bit multiply, float) may appear. It also prints a
count of the render's instructions per sound type's inner loop, the basis of the declared cycles (README).

The open-field checkout needs its toolchain: `git clone https://github.com/etcetc000/open-xy open-xy` inside it, then
`python open-xy/sdk.py toolchain fetch` (open-field docs/build.md).
"""
import argparse
import hashlib
import os
import re
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
SOURCES = ["drums808.cpp", "recipe.json", "../common/screen.h", "../common/clawd.h", "../common/drumpanel.h"]
PACK = "clawd 808 drums.pack"


def run(cmd, cwd):
    print("+ " + " ".join(cmd), flush=True)
    subprocess.run(cmd, cwd=cwd, check=True)


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--open-field", required=True, help="an open-field checkout with open-xy/local/toolchain in it")
    p.add_argument("--out", default=HERE, help="where the pack goes (default: this folder)")
    p.add_argument("--asm", help="also keep the compiler's assembly of drums808.cpp in this file")
    a = p.parse_args()
    of = os.path.abspath(a.open_field)
    if not os.path.isfile(os.path.join(of, "tools", "pack_build.py")):
        sys.exit("not an open-field checkout: " + of)
    if not os.path.isdir(os.path.join(of, "open-xy", "local", "toolchain", "bin")):
        sys.exit("no toolchain in %s/open-xy/local/toolchain: see open-field docs/build.md" % of)

    # A scratch copy of open-field: everything but its build outputs and git history. open-xy is large, so the copy
    # holds it as a directory junction/symlink where the system allows, else as a full copy.
    work = tempfile.mkdtemp(prefix="drums808-build-")
    tree = os.path.join(work, "open-field")
    shutil.copytree(of, tree, ignore=shutil.ignore_patterns(".git", "open-xy", "out", "build", "out-*"))
    try:
        os.symlink(os.path.join(of, "open-xy"), os.path.join(tree, "open-xy"), target_is_directory=True)
    except OSError:
        if os.name == "nt":
            subprocess.run(["cmd", "/c", "mklink", "/J", os.path.join(tree, "open-xy"), os.path.join(of, "open-xy")],
                           check=True, stdout=subprocess.DEVNULL)
        else:
            shutil.copytree(os.path.join(of, "open-xy"), os.path.join(tree, "open-xy"))

    try:
        stage = os.path.join(tree, "drums808")
        os.makedirs(stage)
        for name in SOURCES:
            shutil.copy2(os.path.join(HERE, name), os.path.join(stage, os.path.basename(name)))
        recipe = "drums808/recipe.json"
        py = [sys.executable, "-I"]
        run(py + ["tools/pack_build.py", "card", "--recipe", recipe, "--out", "drums808/drums808_card.s"], tree)

        pack = os.path.join(work, PACK)
        run(py + ["tools/pack_build.py", "build3", "--recipe", recipe, "--profile", "profiles/op1f-1.7.3.json", "--out", pack],
            tree)
        run(py + ["tools/pack_build.py", "check", "--pack", pack], tree)

        asm = os.path.join(tree, "build", "drums808.cpp.s")
        with open(asm, encoding="utf-8", errors="replace") as f:
            text = f.read()
        m = re.search(r"\n_?drums808_render:\n(.*?)\n\t\.size\s+_?drums808_render", text, re.S)
        if not m:
            sys.exit("drums808_render not found in " + asm)
        body = m.group(1)
        calls = re.findall(r"\bcall\s+([^;\s]+)|\bjump\.l\s+(_[^;\s]+)", body, re.I)
        helpers = re.findall(r"___(?:div|udiv|mod|umod|mul|add|sub|fix|float|cmp|neg)[a-z0-9]*", body)
        lines = [l for l in body.split("\n") if l.startswith("\t") and not l.lstrip().startswith(".")]
        print("drums808_render: %d instructions, calls: %s, runtime helpers: %s"
              % (len(lines), [c[0] or c[1] for c in calls] or "none", helpers or "none"))
        if calls or helpers:
            sys.exit("drums808_render calls something: the audio thread must call nothing")
        if a.asm:
            shutil.copy2(asm, a.asm)

        os.makedirs(a.out, exist_ok=True)
        dest = os.path.join(a.out, PACK)
        shutil.copy2(pack, dest)
        shutil.copy2(os.path.join(stage, "drums808_card.s"), os.path.join(HERE, "drums808_card.s"))
        with open(dest, "rb") as f:
            data = f.read()
        print("wrote %s: %d bytes, sha256 %s" % (dest, len(data), hashlib.sha256(data).hexdigest()))
    finally:
        link = os.path.join(tree, "open-xy")
        if os.path.islink(link) or os.path.isjunction(link):
            os.rmdir(link) if os.name == "nt" else os.unlink(link)   # the link only, never the toolchain behind it
        if not os.path.exists(link):
            shutil.rmtree(work, ignore_errors=True)


if __name__ == "__main__":
    main()
