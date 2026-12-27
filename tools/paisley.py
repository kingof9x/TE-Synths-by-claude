#!/usr/bin/env python3
"""The paisley ornament of the macro osc screens (after the art printed on Mutable Instruments' Braids, drawn anew):
a drop with its tail curled round, in layers, with a lace of small rings outside it. One shape for all three devices.

    python3 tools/paisley.py        # writes the two OP-1 tables; op-xy/macroosc/tools/make_panel.py imports `Paisley`

Only the left ornament is stored: the right one is its mirror image.
"""
import math
import pathlib

ROOT = pathlib.Path(__file__).resolve().parents[1]


class Paisley:
    """`tall` px from the drop's top to the tip of its tail, about (0, 0); `at(a, k)` is a point of the layer `k`
    (1 the edge, smaller further in), `a` 0..1 along it from the tail round to the tail, `out` px outwards."""

    TURN, CURL = -0.62, 1.6

    def __init__(self, tall):
        self.r, self.y = 1.0, 0.0
        self.x = 0.0
        edge = [self.at(i / 48, 1) for i in range(2, 47)]
        self.r = tall / (max(y for _, y in edge) - min(y for _, y in edge))
        edge = [self.at(i / 48, 1) for i in range(2, 47)]
        self.y = -(max(y for _, y in edge) + min(y for _, y in edge)) / 2
        self.x = -(max(x for x, _ in edge) + min(x for x, _ in edge)) / 2

    def _plain(self, a, k):
        z = a * 2 * math.pi
        x, y = math.cos(z), math.sin(z) * abs(math.sin(z / 2)) ** 1.25 * 0.86
        x, y = -0.42 + (x + 0.42) * k, y * k
        u = max(0.0, (x + 0.25) / 1.25)
        t, bent = u * u * self.CURL, x - u * u * 0.12
        c, s = math.cos(t), math.sin(t)
        return -0.25 + (bent + 0.25) * c - y * s, (bent + 0.25) * s + y * c

    def normal(self, a, k):
        """Outwards, one px long."""
        (p, q), (r, s) = self._plain(a - 0.004, k), self._plain(a + 0.004, k)
        length = math.hypot(r - p, s - q) or 1
        return self._turned((s - q) / length, -(r - p) / length)

    def _turned(self, x, y):
        c, s = math.cos(self.TURN), math.sin(self.TURN)
        return x * c - y * s, x * s + y * c

    def at(self, a, k, out=0.0):
        x, y = self._turned(*self._plain(a, k))
        nx, ny = self.normal(a, k) if out else (0, 0)
        return self.x + x * self.r + nx * out, self.y + y * self.r + ny * out


LAYERS = (("EDGE", 1.0), ("RIM", 0.90), ("BEADS", 0.82), ("WAVE", 0.72), ("INNER", 0.56), ("SEED_OUT", 0.5), ("SEED_IN", 0.3), ("HEART", 0.24))


def table(tall, points, lace, ticks, lace_out, short):
    """The layers as a C header, Q4 pixels."""
    p = Paisley(tall)
    q = lambda v: round(v * 16)
    ends = 4 / 96
    along = [ends + (1 - 2 * ends) * i / (points - 1) for i in range(points)]
    rows = lambda pts: ", ".join("{%d, %d}" % (q(x), q(y)) for x, y in pts)
    out = [f"enum {{ PAISLEY_POINTS = {points}, PAISLEY_LACE = {lace}, PAISLEY_TICKS = {ticks} }};",
           "enum { " + ", ".join("PAISLEY_" + n for n, _ in LAYERS) + ", PAISLEY_LAYERS };",
           f"static const {short} PAISLEY_AT[PAISLEY_LAYERS][PAISLEY_POINTS][2] = {{"]
    out += ["    {" + rows(p.at(a, k) for a in along) + "}," for _, k in LAYERS]
    out += ["};", "// Outwards from the wave's layer, 256 long.",
            f"static const {short} PAISLEY_OUT[PAISLEY_POINTS][2] = {{" +
            ", ".join("{%d, %d}" % tuple(round(v * 256) for v in p.normal(a, 0.72)) for a in along) + "};",
            f"static const {short} PAISLEY_RING[PAISLEY_LACE][2] = {{" +
            rows(p.at(0.05 + 0.9 * (i + 1) / (lace + 1), 1, lace_out) for i in range(lace)) + "};",
            f"static const {short} PAISLEY_TICK[PAISLEY_TICKS][4] = {{" +
            ", ".join("{%d, %d, %d, %d}" % tuple(q(v) for k in (0.985, 0.92) for v in p.at(0.05 + 0.9 * i / ticks, k)) for i in range(ticks)) + "};"]
    return "\n".join(out)


def wrapped(text, width=118):
    lines = []
    for line in text.split("\n"):
        while len(line) > width:
            cut = line.rfind(" ", 0, width)
            lines.append(line[:cut])
            line = "    " + line[cut + 1:]
        lines.append(line)
    return "\n".join(lines) + "\n"


NOTE = "Written by tools/paisley.py (the repository's): the paisley ornament's layers about its middle, in 16ths of a pixel."
if __name__ == "__main__":
    (ROOT / "op-1-field/synths-and-effects/macroosc/paisley.h").write_text(
        f"// {NOTE}\n#pragma once\n\n" + wrapped(table(110, 89, 27, 54, 8, "short")))
    (ROOT / "op-1/plugins/macroosc/paisley.h").write_text(
        f"/* {NOTE} */\n#ifndef PAISLEY_H\n#define PAISLEY_H\n#include <stdint.h>\n\n" +
        wrapped(table(64, 45, 17, 24, 5, "int16_t")).replace("// Outwards from the wave's layer, 256 long.", "/* outwards from the wave's layer, 256 long */") + "#endif\n")
    p = Paisley(100)
    xs = [p.at(i / 96, 1)[0] for i in range(4, 93)]
    print(f"100 px tall, {max(xs) - min(xs):.0f} wide")
