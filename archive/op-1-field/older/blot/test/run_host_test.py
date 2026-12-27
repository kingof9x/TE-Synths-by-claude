"""Build and run blot's host test on this computer.

    python -I blot/test/run_host_test.py [--op1r-src <checkout of op1r-src>]

It compiles blot/blot.cpp's render for the PC as a 32-bit program (open-field's header holds the unit's 32-bit layouts)
with the first compiler it finds: Microsoft's cl (Visual Studio or its Build Tools, through vcvars32.bat) on Windows,
else g++ -m32 or clang++ -m32. With --op1r-src it also compiles the DSP half of op1r's original blot.c and checks
blot's render against it sample for sample. Before that it checks that gen_tables.py still gives blot_tables.h.
Output goes to blot/test/out/ (the program, and blot_demo.wav to listen to).

This is a test on a computer. It says nothing about the OP-1 Field: not the assembly oscillator, not the cost in
cycles, not the page.

Copyright (C) 2026 the op1-acid contributors. GPL-3.0-or-later (see blot/NOTICE).
"""
import argparse
import glob
import os
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
BLOT = os.path.dirname(HERE)
OUT = os.path.join(HERE, "out")
OPEN_FIELD_HEADER = "build_r6e_card.h"


def check_tables():
    made = subprocess.run([sys.executable, "-I", os.path.join(BLOT, "gen_tables.py")], capture_output=True, text=True, check=True).stdout
    with open(os.path.join(BLOT, "blot_tables.h"), encoding="ascii") as f:
        kept = f.read()
    same = made.replace("\r\n", "\n") == kept.replace("\r\n", "\n")
    print("0. gen_tables.py at 88,200 Hz gives blot_tables.h: %s" % ("ok" if same else "NO: the tables differ"), flush=True)
    return same


def reference_part(op1r_src):
    """The part of op1r's blot.c before its engine table (the DSP), written into out/."""
    path = os.path.join(op1r_src, "synth_sdk", "plugins", "blot", "blot.c")
    with open(path, encoding="utf-8") as f:
        text = f.read()
    cut = text.index("const op1_engine_t ENGINE_blot")
    with open(os.path.join(OUT, "blot_ref_part.c"), "w", encoding="utf-8", newline="\n") as f:
        f.write("/* copied by run_host_test.py from op1r-src synth_sdk/plugins/blot/blot.c, up to its engine table */\n")
        f.write(text[:cut])
    shutil.copyfile(os.path.join(BLOT, "blot_tables.h"), os.path.join(OUT, "blot_tables.h"))


def msvc_vcvars():
    roots = [os.environ.get("ProgramFiles(x86)", r"C:\Program Files (x86)"), os.environ.get("ProgramFiles", r"C:\Program Files")]
    found = []
    for root in roots:
        found += glob.glob(os.path.join(root, "Microsoft Visual Studio", "*", "*", "VC", "Auxiliary", "Build", "vcvars32.bat"))
    return sorted(found)[-1] if found else None


def build(include, with_ref):
    exe = os.path.join(OUT, "blot_host_test.exe" if os.name == "nt" else "blot_host_test")
    test = os.path.join(HERE, "blot_host_test.cpp")
    vcvars = msvc_vcvars() if os.name == "nt" else None
    if vcvars:
        script = os.path.join(OUT, "build.bat")
        lines = ['@call "%s" >nul' % vcvars, "@cd /d \"%s\"" % OUT]
        objs = []
        if with_ref:
            lines.append('cl /nologo /c /O2 /W3 /TC /std:c11 /I"%s" /I"%s" "%s" /Foref_glue.obj'
                         % (os.path.join(HERE, "ref"), OUT, os.path.join(HERE, "ref", "ref_glue.c")))
            lines.append("@if errorlevel 1 exit /b 1")
            objs.append("ref_glue.obj")
        lines.append('cl /nologo /O2 /W3 /EHsc /std:c++17 /D_CRT_SECURE_NO_WARNINGS %s /I"%s" /I"%s" "%s" %s /Fe"%s"'
                     % ("/DBLOT_WITH_REF" if with_ref else "", include, BLOT, test, " ".join(objs), exe))
        with open(script, "w", encoding="ascii") as f:
            f.write("\r\n".join(lines) + "\r\n")
        done = subprocess.run(["cmd", "/c", script])
    else:
        cxx = shutil.which("g++") or shutil.which("clang++")
        cc = shutil.which("gcc") or shutil.which("clang")
        if not cxx:
            raise SystemExit("no compiler found: install Visual Studio Build Tools (Windows) or g++ with 32-bit support")
        objs = []
        if with_ref:
            obj = os.path.join(OUT, "ref_glue.o")
            subprocess.run([cc, "-m32", "-O2", "-std=c11", "-c", "-I", os.path.join(HERE, "ref"), "-I", OUT,
                            os.path.join(HERE, "ref", "ref_glue.c"), "-o", obj], check=True)
            objs.append(obj)
        done = subprocess.run([cxx, "-m32", "-O2", "-std=c++17", "-I", include, "-I", BLOT] + (["-DBLOT_WITH_REF"] if with_ref else [])
                              + [test] + objs + ["-lm", "-o", exe])
    if done.returncode:
        raise SystemExit("the host test did not compile (exit %d)" % done.returncode)
    return exe


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--open-field", help="a checkout of open-field, for its header module/%s" % OPEN_FIELD_HEADER, required=True)
    ap.add_argument("--op1r-src", help="a checkout of op1r-src, to compare against the original blot")
    args = ap.parse_args()
    include = os.path.join(os.path.abspath(args.open_field), "module")
    if not os.path.isfile(os.path.join(include, OPEN_FIELD_HEADER)):
        raise SystemExit("%s has no %s" % (include, OPEN_FIELD_HEADER))
    os.makedirs(OUT, exist_ok=True)
    tables_ok = check_tables()
    sys.stdout.flush()
    if args.op1r_src:
        reference_part(os.path.abspath(args.op1r_src))
    exe = build(include, bool(args.op1r_src))
    done = subprocess.run([exe, BLOT + os.sep + "test", OUT])
    return 0 if done.returncode == 0 and tables_ok else 1


if __name__ == "__main__":
    sys.exit(main())
