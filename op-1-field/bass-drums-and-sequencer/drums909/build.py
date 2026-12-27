"""Builds drums909.pack with open-field's own pack tool.

open-field's tool only builds packs that sit inside an open-field folder, so this script copies an open-field
checkout (with open-xy's pinned Blackfin toolchain in its open-xy/ folder, see open-field's docs/build.md) into a
temporary folder, puts this pack's files in examples/drums909/ there, builds, and copies the results back into out/.

    python -I build.py --open-field <path to an open-field checkout with open-xy/ fetched>

Results in out/ (not committed): drums909.pack, drums909_card.s (generated card), drums909_render.dis (the render
function's disassembly, used for the cycle estimate) and build.txt (what was run and the pack's SHA-256).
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


def run(cmd, cwd, log):
    log.append("$ " + " ".join(cmd))
    p = subprocess.run(cmd, cwd=cwd, capture_output=True, text=True)
    log.append(p.stdout.strip())
    if p.stderr.strip():
        log.append(p.stderr.strip())
    if p.returncode != 0:
        print("\n".join(log))
        sys.exit("FAILED (exit %d): %s" % (p.returncode, " ".join(cmd)))
    return p.stdout


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--open-field", required=True, help="an open-field checkout with open-xy/ and its toolchain")
    ap.add_argument("--keep", action="store_true", help="keep the temporary build folder")
    args = ap.parse_args()
    src_root = os.path.abspath(args.open_field)
    if not os.path.isfile(os.path.join(src_root, "tools", "pack_build.py")):
        sys.exit("not an open-field checkout: " + src_root)
    tool_bin = os.path.join(src_root, "open-xy", "local", "toolchain", "bin")
    if not os.path.isdir(tool_bin):
        sys.exit("open-xy's toolchain is missing: run `python open-xy/sdk.py toolchain fetch` in the open-field folder")

    out = os.path.join(HERE, "out")
    os.makedirs(out, exist_ok=True)
    for name in ("drums909.pack", "drums909_card.s", "drums909_render.dis", "build.txt"):
        if os.path.exists(os.path.join(out, name)):
            os.remove(os.path.join(out, name))

    tmp = tempfile.mkdtemp(prefix="drums909-")
    root = os.path.join(tmp, "open-field")
    log = []
    try:
        shutil.copytree(src_root, root, ignore=shutil.ignore_patterns(".git", "out", "build", "__pycache__"))
        ex = os.path.join(root, "examples", "drums909")
        os.makedirs(ex)
        for name in ("drums909.cpp", "drums909_tables.h"):
            shutil.copy(os.path.join(HERE, "src", name), ex)
        for name in ("screen.h", "clawd.h", "drumpanel.h"):
            shutil.copy(os.path.join(HERE, "..", "common", name), ex)
        shutil.copy(os.path.join(HERE, "recipe.json"), ex)
        py = [sys.executable, "-I"]
        run(py + ["tools/pack_build.py", "card", "--recipe", "examples/drums909/recipe.json",
                  "--out", "examples/drums909/drums909_card.s"], root, log)
        os.makedirs(os.path.join(root, "out"))
        run(py + ["tools/pack_build.py", "build3", "--recipe", "examples/drums909/recipe.json",
                  "--profile", "profiles/op1f-1.7.3.json", "--out", "out/drums909.pack"], root, log)

        # The render's disassembly: proof it makes no call, and the input to the cycle estimate.
        obj = os.path.join(root, "build", "drums909.cpp.o")
        dis = run([os.path.join(tool_bin, "bfin-elf-objdump"), "-d", "--no-show-raw-insn", obj], root, log)
        m = re.search(r"^[0-9a-f]+ <(_?drums909_render)>:\n(.*?)(?=^[0-9a-f]+ <|\Z)", dis, re.S | re.M)
        if not m:
            sys.exit("drums909_render not found in the object's disassembly")
        body = m.group(2)
        with open(os.path.join(out, "drums909_render.dis"), "w", newline="\n") as f:
            f.write(m.group(1) + ":\n" + body)
        calls = [l for l in body.splitlines() if re.search(r"\bCALL\b", l)]
        log.append("render: %d instructions, %d calls" % (len([l for l in body.splitlines() if ":" in l]), len(calls)))
        if calls:
            print("\n".join(log))
            sys.exit("render makes a call, which the audio thread's rules forbid:\n" + "\n".join(calls))

        pack = os.path.join(root, "out", "drums909.pack")
        shutil.copy(pack, out)
        shutil.copy(os.path.join(ex, "drums909_card.s"), out)
        data = open(pack, "rb").read()
        digest = hashlib.sha256(data).hexdigest()
        log.append("drums909.pack: %d bytes, sha256 %s" % (len(data), digest))
        with open(os.path.join(out, "build.txt"), "w", newline="\n") as f:
            f.write("\n".join(log).replace(tmp, "<tmp>") + "\n")
        print("\n".join(log[-2:]))
        print("built", os.path.join(out, "drums909.pack"))
    finally:
        if args.keep:
            print("kept", root)
        else:
            shutil.rmtree(tmp, ignore_errors=True)


if __name__ == "__main__":
    main()
