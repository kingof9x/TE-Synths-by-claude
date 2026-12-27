"""The files the tempo effects (sync delay, tape echo, spew) share, for each machine's
tools/make_panel.py. A machine folder must build on its own, so each keeps copies.

fxcore.h is the sound code all three devices run (common/fxcore.h, plain C). The
Open-XY source check allows a machine no conditional compilation, so the copy here
has its include guard and its C / C++ switch taken out.
"""
import pathlib
import re
import shutil

TOOLS = pathlib.Path(__file__).resolve().parent
CORE = TOOLS.parents[1] / "op-1" / "common" / "fxcore.h"
SCENE = TOOLS.parents[1] / "op-1" / "common" / "spewscene.h"


def core_text():
    text = CORE.read_text()
    text, guard = re.subn(r"#ifndef FXCORE_H\n#define FXCORE_H\n", "#pragma once\n", text)
    text, null = re.subn(r"#ifdef __cplusplus\n(#define FXC_NULL 0\n)#else\n.*?\n#endif\n", r"\1", text)
    text, end = re.subn(r"\n#endif\s*$", "\n", text)
    assert (guard, null, end) == (1, 1, 1), (guard, null, end)
    assert not re.search(r"^\s*#\s*(if|ifdef|ifndef|elif|else|endif)\b", text, re.M)
    return text.replace(" */\n", "\n * This copy is written by op-xy/tools/fx_files.py from common/fxcore.h: edit that one. */\n", 1)


def scene_text():
    """spewscene.h, what happens on spew's screen, for spew alone."""
    text, guard = re.subn(r"#ifndef SPEWSCENE_H\n#define SPEWSCENE_H\n", "#pragma once\n", SCENE.read_text())
    text, end = re.subn(r"\n#endif\s*$", "\n", text)
    assert (guard, end) == (1, 1), (guard, end)
    assert not re.search(r"^\s*#\s*(if|ifdef|ifndef|elif|else|endif)\b", text, re.M)
    return text.replace(" */\n", "\n * This copy is written by op-xy/tools/fx_files.py from common/spewscene.h: edit that one. */\n", 1)


def refresh(root):
    (root / "fxcore.h").write_text(core_text())
    for name in ("fx_xy.h", "fx_page.h", "clawd_motion.h"):
        shutil.copyfile(TOOLS / name, root / name)
    shutil.copyfile(TOOLS / "fx_check.h", root / "tests" / "fx_check.h")
