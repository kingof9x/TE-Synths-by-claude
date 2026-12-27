#!/usr/bin/env python3
# Rough worst-case cycle estimate for one bass808_render call, read from the compiled code.
#   python -I bass808/tools/estimate_cycles.py <bass808.dis> <fold.dis> name=lo-hi[/per] ...
# bass808.dis and fold.dis are `bfin-elf-objdump -d` of the compiled objects (build.sh writes bass808.dis; fold.dis
# comes from building open-field's examples/fold the same way). Each name=lo-hi gives an address range of
# bass808_render's per-frame code; /8 means the range runs once every 8 frames.
#
# Model: one cycle per instruction, plus 4 more for each 32-bit multiply (R0 *= R1), times a factor taken from
# open-field's fold example, whose peak the OP-1 Field measured (22,235 cycles a voice, docs/level-9.md) against the
# same model applied to its own loop. Then the code outside the loop is added once, as if every instruction ran.
# This is an estimate from a computer build, not a measurement on the unit.
import re
import sys

FOLD_PEAK = 22235      # measured on a unit by open-field (docs/level-9.md)
FOLD_LOOP = (0x102, 0x1fc)


def load(path, fn):
    on, ins = False, []
    for line in open(path):
        if re.match(r"[0-9a-f]+ <%s>:" % fn, line):
            on = True
            continue
        if on and re.match(r"[0-9a-f]+ <", line):
            break
        m = re.match(r"\s*([0-9a-f]+):\t[0-9a-f ]+\t(.*)", line)
        if on and m:
            ins.append((int(m.group(1), 16), m.group(2)))
    return ins


def model(ins, lo, hi):
    sel = [i for a, i in ins if lo <= a <= hi]
    mul32 = sum(1 for i in sel if re.search(r"[RP]\d \*= [RP]\d", i))
    return len(sel), mul32, len(sel) + 4 * mul32


def main():
    mine, fold = load(sys.argv[1], "bass808_render"), load(sys.argv[2], "fold_render")
    n, m, c = model(fold, *FOLD_LOOP)
    factor = FOLD_PEAK / (c * 128.0)
    print("fold loop: %d instructions, %d 32-bit multiplies, model %d cycles a frame; unit peak %d -> factor %.2f"
          % (n, m, c, FOLD_PEAK, factor))
    per_frame, covered = 0.0, set()
    for arg in sys.argv[3:]:
        name, span = arg.split("=")
        every = 1
        if "/" in span:
            span, every = span.split("/")
            every = int(every)
        lo, hi = (int(x, 16) for x in span.split("-"))
        n, m, c = model(mine, lo, hi)
        covered.update(a for a, _ in mine if lo <= a <= hi)
        per_frame += c / float(every)
        print("bass808 %-10s %#x-%#x: %3d instructions, %d 32-bit multiplies, %d cycles, every %d frame(s)" % (name, lo, hi, n, m, c, every))
    rest = [i for a, i in mine if a not in covered]
    rest_cycles = len(rest) + 4 * sum(1 for i in rest if re.search(r"[RP]\d \*= [RP]\d", i))
    block = per_frame * 128
    print("per frame (worst path): %.1f cycles; 128 frames: %d; code outside the loop (all of it, once): %d" % (per_frame, block, rest_cycles))
    print("estimate with fold's factor: %d cycles a render" % (block * factor + rest_cycles))


if __name__ == "__main__":
    main()
