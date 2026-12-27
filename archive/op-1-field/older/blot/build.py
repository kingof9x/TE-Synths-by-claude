"""Build blot.pack with open-field's own tools, from a checkout of open-field kept outside this repository.

    python -I blot/build.py --open-field <open-field checkout> [--out <new folder>]

The checkout needs open-xy's pinned Blackfin toolchain in <checkout>/open-xy (open-field's docs/build.md:
`git clone https://github.com/etcetc000/open-xy open-xy` and `python open-xy/sdk.py toolchain fetch`).

open-field's pack tool must run from the root of an open-field tree, so this script makes a throwaway one: it takes
`tools`, `linker`, `module` and `profiles` from the open-field commit named below (git archive, whatever the checkout
stands at), copies open-xy's `tooling` and `local/toolchain` beside them, and copies this folder in as `blot/`. Then:
  1. it writes the card again from recipe.json and checks it is the same as blot/blot_card.s (the card is generated);
  2. it builds blot.pack (tools/pack_build.py build3, profile op1f-1.7.3) into the output folder;
  3. it runs tools/pack_build.py check on the result.
Nothing is written into the open-field checkout, and nothing of the firmware is read.

Copyright (C) 2026 the op1-acid contributors. GPL-3.0-or-later (see NOTICE).
"""
import argparse
import filecmp
import io
import os
import shutil
import subprocess
import sys
import tarfile
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
OPEN_FIELD_COMMIT = "4c3f408cb63a356295971354ff3aa857a8bae1c3"   # open-field release 0.50 (base 76)
PROFILE = "profiles/op1f-1.7.3.json"


def run(work, words):
    print("  " + " ".join(words), flush=True)
    done = subprocess.run([sys.executable, "-I", "-B"] + words, cwd=work)
    if done.returncode:
        raise SystemExit("failed (%d): %s" % (done.returncode, " ".join(words)))


def stage(open_field, open_xy, work):
    there = subprocess.run(["git", "-C", open_field, "cat-file", "-e", OPEN_FIELD_COMMIT + "^{commit}"], capture_output=True)
    if there.returncode:
        raise SystemExit("%s has no commit %s of open-field: run git fetch there" % (open_field, OPEN_FIELD_COMMIT))
    done = subprocess.run(["git", "-C", open_field, "-c", "core.autocrlf=false", "archive", "--format=tar", OPEN_FIELD_COMMIT,
                           "--", "tools", "linker", "module", "profiles"], capture_output=True)
    if done.returncode:
        raise SystemExit("git archive of open-field: %s" % done.stderr.decode("utf-8", "replace").strip())
    with tarfile.open(fileobj=io.BytesIO(done.stdout)) as archive:
        archive.extractall(work, **({"filter": "data"} if hasattr(tarfile, "data_filter") else {}))
    for part in ("tooling", os.path.join("local", "toolchain")):
        source = os.path.join(open_xy, part)
        if not os.path.isdir(source):
            raise SystemExit("%s is not there: open-field's docs/build.md says how to fetch the toolchain" % source)
        shutil.copytree(source, os.path.join(work, "open-xy", part), ignore=shutil.ignore_patterns("__pycache__"))
    shutil.copytree(HERE, os.path.join(work, "blot"), ignore=shutil.ignore_patterns("__pycache__", "out", "build", "test"))
    os.makedirs(os.path.join(work, "build"))


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--open-field", required=True, help="a git checkout of open-field holding commit %s" % OPEN_FIELD_COMMIT[:7])
    ap.add_argument("--open-xy", help="open-xy with its toolchain fetched (default: <open-field>/open-xy)")
    ap.add_argument("--out", default=os.path.join(HERE, "out"), help="a new or empty folder for blot.pack (default blot/out)")
    ap.add_argument("--keep", action="store_true", help="keep the throwaway work tree and say where it is")
    ap.add_argument("--card", action="store_true", help="only write blot/blot_card.s again from recipe.json (after changing the recipe)")
    args = ap.parse_args()
    out = os.path.abspath(args.out)
    if not args.card and os.path.exists(out) and os.listdir(out):
        raise SystemExit("%s is not empty: name a new folder with --out" % out)
    if not args.card:
        os.makedirs(out, exist_ok=True)
    work = tempfile.mkdtemp(prefix="blot-build-")
    try:
        stage(os.path.abspath(args.open_field), os.path.abspath(args.open_xy or os.path.join(args.open_field, "open-xy")), work)
        card = os.path.join(work, "build", "blot_card.s")
        run(work, ["tools/pack_build.py", "card", "--recipe", "blot/recipe.json", "--out", card])
        if args.card:
            shutil.copyfile(card, os.path.join(HERE, "blot_card.s"))
            print("wrote %s" % os.path.join(HERE, "blot_card.s"))
            return 0
        if not filecmp.cmp(card, os.path.join(work, "blot", "blot_card.s"), shallow=False):
            raise SystemExit("blot/blot_card.s is not what recipe.json gives: regenerate it (python -I blot/build.py --card)")
        pack = os.path.join(work, "built", "blot.pack")
        os.makedirs(os.path.dirname(pack))
        run(work, ["tools/pack_build.py", "build3", "--recipe", "blot/recipe.json", "--profile", PROFILE, "--out", pack])
        run(work, ["tools/pack_build.py", "check", "--pack", pack])
        shutil.copyfile(pack, os.path.join(out, "blot.pack"))
        for name in os.listdir(os.path.join(work, "build")):           # the linked listing, for reading the code's cost
            if name.endswith((".dis.txt", ".elf", ".map")):
                shutil.copyfile(os.path.join(work, "build", name), os.path.join(out, name))
        print("wrote %s" % os.path.join(out, "blot.pack"))
    finally:
        if args.keep:
            print("work tree kept at %s" % work)
        else:
            shutil.rmtree(work, ignore_errors=True)
    return 0


if __name__ == "__main__":
    sys.exit(main())
