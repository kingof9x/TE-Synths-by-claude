#!/usr/bin/env python3
"""The paisley wheels of the braids screens, after the art printed on Mutable Instruments' Braids, drawn anew: two
large paisleys curled round each other inside a scalloped lace edge. One shape for all three devices.

    python3 tools/paisley.py        # writes the two OP-1 tables; op-xy/macroosc/tools/make_panel.py imports `Wheel`

Only one paisley of the left wheel is stored: the other is the same turned by half a turn, and the right wheel is the
mirror image.
"""
import math
import pathlib

ROOT = pathlib.Path(__file__).resolve().parents[1]
FULL = 2 * math.pi


def through(points, x):
    """The value at x of a line through `points`."""
    for (x0, y0), (x1, y1) in zip(points, points[1:]):
        if x <= x1 or (x1, y1) == points[-1]:
            return y0 + (y1 - y0) * min(1.0, max(0.0, (x - x0) / (x1 - x0)))


class Wheel:
    """A wheel of radius `r` about (0, 0). A paisley is a comma: a round head, and a body that thins as it runs round
    the rim. `spine(z)` is a point of its middle line, `z` radians round from the head; `edge(k)` is the outline of the
    layer `k` (1 the edge, smaller further in), tail to tail round the head, as points with their way outwards."""

    FROM_MIDDLE = ((0, .46), (.5, .485), (1, .535), (1.5, .615), (1.85, .69), (2.14, .755), (2.4, .82), (2.7, .89), (3, .955))
    HALF_WIDTH = ((0, .415), (.5, .41), (1, .375), (1.5, .305), (1.85, .24), (2.14, .18), (2.4, .12), (2.7, .055), (3, .012))
    TAIL = 3.0

    def __init__(self, r, steps):
        self.r, self.inner, self.steps = r, r * 0.985, steps
        self.head = round(steps * 0.7)                        # points round the head
        self.points = 2 * (steps + 1) + self.head - 1

    def spine(self, z):
        d = through(self.FROM_MIDDLE, z) * self.inner
        return math.cos(z) * d, math.sin(z) * d

    def half(self, z):
        return through(self.HALF_WIDTH, z) * self.inner

    def edge(self, k):
        end, left, right = self.TAIL - (1 - k) * 1.5, [], []
        for i in range(self.steps + 1):
            z = end * i / self.steps
            (x, y), (p, q) = self.spine(z), self.spine(z + 0.02)
            length = math.hypot(p - x, q - y)
            nx, ny, w = (q - y) / length, -(p - x) / length, self.half(z) * k
            left.append((x + nx * w, y + ny * w, nx, ny))
            right.append((x - nx * w, y - ny * w, -nx, -ny))
        x, y = self.spine(0)
        nx, ny = left[0][2], left[0][3]
        turn, w, cap = math.atan2(-ny, -nx), self.half(0) * k, []
        ahead = self.spine(0.02)
        back = math.atan2(y - ahead[1], x - ahead[0])
        way = 1 if (back - turn) % FULL < math.pi else -1
        for i in range(1, self.head):
            a = turn + way * math.pi * i / self.head
            cap.append((x + math.cos(a) * w, y + math.sin(a) * w, math.cos(a), math.sin(a)))
        return right[::-1] + cap + left

    def lace(self, scallops, arc):
        """The scalloped edge as one closed run of points, `arc` a scallop, from the middle of the first dip."""
        size, out = self.r * math.pi / scallops * 1.02, []
        for i in range(scallops):
            a = (i + 0.5) / scallops * FULL
            x, y = math.cos(a) * self.r * 1.01, math.sin(a) * self.r * 1.01
            out += [(x + math.cos(a + math.pi * (j / arc - 0.5)) * size, y + math.sin(a + math.pi * (j / arc - 0.5)) * size) for j in range(arc)]
        return out

    def leaves(self, first, step, most=6, least=1.4, wide=0.22):
        """Chevrons down the middle of the body, small towards the tail: each three points."""
        out = []
        for i in range(most):
            z = first + i * step
            w = self.half(z) * wide
            if w < least:
                break
            (x, y), q = self.spine(z), z + math.pi / 2
            tip = (x + math.cos(q) * w * 0.8, y + math.sin(q) * w * 0.8)
            ends = [(x + math.cos(q + e * 2.2) * w * 1.3, y + math.sin(q + e * 2.2) * w * 1.3) for e in (-1, 1)]
            out.append((ends[0], tip, ends[1]))
        return out

    def hook(self):
        """The middle of the ring at the end of the tail."""
        return math.cos(3.02) * self.inner * 0.9, math.sin(3.02) * self.inner * 0.9


def table(r, steps, layers, scallops, arc, leaf, short):
    """The layers as a C header, Q4 pixels; the ways outwards 256 long."""
    w = Wheel(r, steps)
    q = lambda v: round(v * 16)
    rows = lambda points: ", ".join("{%d, %d}" % (q(p[0]), q(p[1])) for p in points)
    leaves = w.leaves(*leaf)
    out = [f"enum {{ PAISLEY_POINTS = {w.points}, PAISLEY_SCALLOPS = {scallops}, PAISLEY_ARC = {arc}, PAISLEY_LACE = {scallops * arc}, PAISLEY_LEAVES = {len(leaves)}, PAISLEY_RADIUS = {r} }};",
           "enum { " + ", ".join("PAISLEY_" + n for n, _ in layers) + ", PAISLEY_LAYERS };",
           f"static const {short} PAISLEY_AT[PAISLEY_LAYERS][PAISLEY_POINTS][2] = {{"]
    out += ["    {" + rows(w.edge(k)) + "}," for _, k in layers]
    waves = [(n, k) for n, k in layers if n in ("WAVE", "SECOND")]
    out += ["};", "// Outwards from the two waves' layers, 256 long.", f"static const {short} PAISLEY_OUT[{len(waves)}][PAISLEY_POINTS][2] = {{"]
    out += ["    {" + ", ".join("{%d, %d}" % (round(p[2] * 256), round(p[3] * 256)) for p in w.edge(k)) + "}," for _, k in waves]
    out += ["};", f"static const {short} PAISLEY_SCALLOP[PAISLEY_LACE][2] = {{" + rows(w.lace(scallops, arc)) + "};",
            f"static const {short} PAISLEY_LEAF[PAISLEY_LEAVES][3][2] = {{" + ", ".join("{" + rows(v) + "}" for v in leaves) + "};",
            f"static const {short} PAISLEY_HEART[2] = {rows([w.spine(0)])}, PAISLEY_HOOK[2] = {rows([w.hook()])};"]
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


NOTE = "Written by tools/paisley.py (the repository's): a paisley of the left wheel about the wheel's middle, in 16ths of a pixel."
if __name__ == "__main__":
    layers = (("EDGE", .99), ("LADDER_OUT", .88), ("LADDER_IN", .78), ("BEADS", .655), ("WAVE", .5), ("SECOND", .36))
    (ROOT / "op-1-field/synths-and-effects/macroosc/paisley.h").write_text(
        f"// {NOTE}\n#pragma once\n\n" + wrapped(table(51, 30, layers, 22, 6, (.62, .24), "short")))
    layers = (("EDGE", .97), ("BEADS", .77), ("WAVE", .54), ("SECOND", .38))
    (ROOT / "op-1/plugins/macroosc/paisley.h").write_text(
        f"/* {NOTE} */\n#ifndef PAISLEY_H\n#define PAISLEY_H\n#include <stdint.h>\n\n" +
        wrapped(table(36, 16, layers, 14, 3, (.62, .33, 4, 1.4, .2), "int16_t"))
        .replace("// Outwards from the two waves' layers, 256 long.", "/* outwards from the two waves' layers, 256 long */") + "#endif\n")
