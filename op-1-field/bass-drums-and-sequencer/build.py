#!/usr/bin/env python3
"""Fetches what the packs need, builds them and runs their PC tests.

    python build.py fetch    # check out open-field and open-xy at the pinned commits, get the toolchain
    python build.py build    # build every pack into out/ (each folder's own build script does the work)
    python build.py test     # compile each engine for the PC, run its tests, draw its page (needs g++ with -m32, Pillow)

The Blackfin toolchain comes only for Windows and macOS, so the packs are built by GitHub Actions on Windows
(.github/workflows/op-1-field.yml). Sounds, MIDI files and pictures of the pages go to out/test.
"""
import json
import os
import shutil
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

ROOT = os.path.dirname(os.path.abspath(__file__))
PINS = json.load(open(os.path.join(ROOT, "open-field.json")))
OF = os.path.join(ROOT, "work", "open-field")
OUT = os.path.join(ROOT, "out")
# A pack's folder, its test, and the file or folder its test writes.
TESTS = [("bass808", "tests/host_test.cpp", "bass808_demo.wav"), ("drums808", "tests/host_test.cpp", "drums808_beat.wav"),
         ("drums909", "test/host_test.cpp", "drums909_beat.wav"), ("seq", "tests/host_test.cpp", "midi")]


def run(cmd, cwd=ROOT):
    print("+", " ".join(cmd), flush=True)
    subprocess.run(cmd, cwd=cwd, check=True)


def checkout(pin, where):
    if os.path.isdir(os.path.join(where, ".git")):
        return
    os.makedirs(where, exist_ok=True)
    run(["git", "init", "-q"], where)
    run(["git", "fetch", "-q", "--depth", "1", pin["repository"], pin["commit"]], where)
    run(["git", "checkout", "-q", "FETCH_HEAD"], where)


def fetch():
    checkout(PINS["open_field"], OF)
    checkout(PINS["open_xy"], os.path.join(OF, "open-xy"))
    run([sys.executable, "sdk.py", "toolchain", "fetch"], os.path.join(OF, "open-xy"))


def bash():
    """Git's own bash on Windows, where plain `bash` may be the Subsystem for Linux's."""
    at = os.path.dirname(shutil.which("git") or "") if os.name == "nt" else ""
    while at and at != os.path.dirname(at):               # git.exe is in Git/cmd, Git/bin or Git/mingw64/bin
        if os.path.isfile(os.path.join(at, "bin", "bash.exe")):
            return os.path.join(at, "bin", "bash.exe")
        at = os.path.dirname(at)
    return "bash"


def build():
    os.makedirs(OUT, exist_ok=True)
    of = OF.replace("\\", "/")
    run([bash(), "bass808/build.sh", of, "out/clawd 808 bass.pack"])
    run([sys.executable, "-I", "drums808/build.py", "--open-field", OF, "--out", OUT])
    run([sys.executable, "-I", "drums909/build.py", "--open-field", OF])
    os.replace(os.path.join(ROOT, "drums909", "out", "drums909.pack"), os.path.join(OUT, "clawd 909 drums.pack"))
    run([bash(), "seq/build.sh", of, os.path.join(OUT, "clawd acid seq.pack").replace("\\", "/")])


def test():
    checkout(PINS["open_field"], OF)
    where = os.path.join(OUT, "test")
    os.makedirs(os.path.join(where, "midi"), exist_ok=True)

    def one(pack):
        name, source, writes = pack
        exe = os.path.join(where, "test_" + name)
        out = subprocess.run(["g++", "-m32", "-std=gnu++11", "-O2", "-Wall", "-DOP1F_HOST", "-I" + os.path.join(OF, "module"),
                              "-Icommon", os.path.join(name, source), "-o", exe], cwd=ROOT, capture_output=True, text=True)
        text = out.stdout + out.stderr
        if not out.returncode:
            out = subprocess.run([exe, os.path.join(where, writes), os.path.join(where, name)], cwd=ROOT, capture_output=True, text=True)
            text += out.stdout + out.stderr
        return name, out.returncode, text

    failed = []
    with ThreadPoolExecutor() as pool:                    # side by side, each one's output kept together
        for name, code, text in pool.map(one, TESTS):
            print(f"==== {name}\n{text}", flush=True)
            if code:
                failed.append(name)
    for page in sorted(f for f in os.listdir(where) if f.endswith(".page")):
        base = os.path.join(where, page[:-5])
        run([sys.executable, "common/host/preview.py", base + ".page", base + ".png",
             os.path.join(OF, "module", "build_r6b_paint.cpp")])
    if failed:
        sys.exit("tests failed: " + ", ".join(failed))


if __name__ == "__main__":
    {"fetch": fetch, "build": build, "test": test}[sys.argv[1] if len(sys.argv) > 1 else "build"]()
