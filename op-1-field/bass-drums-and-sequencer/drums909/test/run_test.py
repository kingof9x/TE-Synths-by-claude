"""Builds and runs the host test (test/host_test.cpp) with Microsoft's C++ compiler for 32-bit x86 (the header the
engine includes requires 4-byte addresses, like the unit's), then writes a demo beat to out/demo_beat.wav.

    python -I test/run_test.py --open-field <path to an open-field checkout>

Needs Visual Studio Build Tools (vcvars32.bat). Set VCVARS32 to its path if it is not found automatically.
"""
import argparse
import glob
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
PACK = os.path.dirname(HERE)


def find_vcvars():
    if os.environ.get("VCVARS32"):
        return os.environ["VCVARS32"]
    roots = [os.environ.get("ProgramFiles(x86)", r"C:\Program Files (x86)"), os.environ.get("ProgramFiles", r"C:\Program Files")]
    for root in roots:
        hits = sorted(glob.glob(os.path.join(root, "Microsoft Visual Studio", "*", "*", "VC", "Auxiliary", "Build", "vcvars32.bat")))
        if hits:
            return hits[-1]
    sys.exit("vcvars32.bat not found: install Visual Studio Build Tools or set VCVARS32")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--open-field", required=True, help="an open-field checkout (for module/build_r6e_card.h)")
    args = ap.parse_args()
    module = os.path.join(os.path.abspath(args.open_field), "module")
    if not os.path.isfile(os.path.join(module, "build_r6e_card.h")):
        sys.exit("build_r6e_card.h not found under " + module)
    out = os.path.join(PACK, "out")
    os.makedirs(out, exist_ok=True)
    exe = os.path.join(out, "host_test.exe")
    bat = os.path.join(out, "build_host_test.bat")
    with open(bat, "w") as f:
        f.write('@echo off\ncall "%s" >nul\ncl /nologo /std:c++17 /EHsc /W3 /O2 /DOP1F_HOST /I "%s" /I "%s" /Fe:"%s" /Fo:"%s\\\\" "%s" || exit /b 1\n'
                % (find_vcvars(), module, os.path.join(PACK, "..", "common"), exe, out, os.path.join(HERE, "host_test.cpp")))
    p = subprocess.run(["cmd", "/c", bat], capture_output=True, text=True)
    if p.returncode != 0:
        print(p.stdout, p.stderr)
        sys.exit("the host test did not compile")
    wav = os.path.join(out, "demo_beat.wav")
    r = subprocess.run([exe, wav])
    sys.exit(r.returncode)


if __name__ == "__main__":
    main()
