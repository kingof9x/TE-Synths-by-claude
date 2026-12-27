"""Shared helpers for the Clawd screens' artwork generators (each machine's tools/make_panel.py).

An OP-XY screen draws outlines, not pixels, so pixel art is built from boxes on a
grid and traced into one outline per part: a single subpath, every point distinct,
every turn a right angle, at most 64 points (open-xy docs/display.md, "Drawing on
the device").
"""
import math

# The OP-XY screen's own greys, and Clawd's orange: the only colour.
BLACK, WHITE, LIGHT, GREY, MID, DIM, FAINT = "#000000", "#FFFFFF", "#CBCBCB", "#9A9A9A", "#707070", "#5A5A5A", "#3A3A3A"
CLAWD = "#D97757"


def fmt(v):
    s = f"{v:.3f}".rstrip("0").rstrip(".")
    return "0" if s in ("-0", "") else s


def outline(boxes, grid=3.0):
    """The outline of a union of boxes (x, y, w, h), all on `grid`: clockwise, corners only."""
    ox, oy = min(b[0] for b in boxes), min(b[1] for b in boxes)   # the grid starts at the part's own corner
    cells = set()
    for x, y, w, h in ((b[0] - ox, b[1] - oy, b[2], b[3]) for b in boxes):
        for v in (x, y, w, h):
            assert abs(v / grid - round(v / grid)) < 1e-6, (v, grid)
        for i in range(round(x / grid), round((x + w) / grid)):
            for j in range(round(y / grid), round((y + h) / grid)):
                cells.add((i, j))
    edges = {}
    for i, j in cells:
        for inside, a, b in (((i, j - 1), (i, j), (i + 1, j)), ((i + 1, j), (i + 1, j), (i + 1, j + 1)),
                             ((i, j + 1), (i + 1, j + 1), (i, j + 1)), ((i - 1, j), (i, j + 1), (i, j))):
            if inside not in cells:
                assert a not in edges, f"parts touch only at a corner at {a}"
                edges[a] = b
    start = min(edges)
    loop, at = [start], edges[start]
    while at != start:
        loop.append(at)
        at = edges[at]
    assert len(loop) == len(edges), "the boxes make more than one outline (separate parts, or a hole)"
    corners = []
    for k, p in enumerate(loop):
        a, b = loop[k - 1], loop[(k + 1) % len(loop)]
        if (p[0] - a[0]) * (b[1] - p[1]) != (p[1] - a[1]) * (b[0] - p[0]):
            corners.append((p[0] * grid + ox, p[1] * grid + oy))
    assert len(corners) <= 64, len(corners)
    return corners


def ribbon(points, half):
    """A thin closed outline around a polyline: out along one edge, back along the other."""
    out, back = [], []
    for i, (x, y) in enumerate(points):
        a, b = points[max(i - 1, 0)], points[min(i + 1, len(points) - 1)]
        dx, dy = b[0] - a[0], b[1] - a[1]
        length = math.hypot(dx, dy) or 1
        nx, ny = -dy / length * half, dx / length * half
        out.append((x + nx, y + ny))
        back.append((x - nx, y - ny))
    return out + back[::-1]


def path_d(points, dx=0.0, dy=0.0):
    assert len(points) <= 64 and len(set(points)) == len(points)
    return "M" + " L".join(f"{fmt(x - dx)},{fmt(y - dy)}" for x, y in points) + " Z"


def box(x, y, w, h):
    return [(x, y), (x + w, y), (x + w, y + h), (x, y + h)]


class Panel:
    """Collects a machine's artwork in drawing order: still parts, and nodes the screen moves."""

    def __init__(self, prefix):
        self.prefix, self.out, self.nodes = prefix, [], set()

    def note(self, text):
        self.out.append(f"<!-- {text} -->")

    def still(self, points, fill):
        self.out.append(f'<path d="{path_d(points)}" fill="{fill}" stroke="none"/>')

    def node(self, index, points, origin, fill, stroke=None, width=0.5, hidden=False):
        """Node `index`: its points are given on screen and stored about `origin`."""
        assert index not in self.nodes, index
        self.nodes.add(index)
        ox, oy = origin
        at = (640, 320) if hidden else origin
        self.out.append(f'<path id="{self.prefix}_node_{index}" transform="matrix(1 0 0 1 {fmt(at[0])} {fmt(at[1])})" '
                        f'd="{path_d(points, ox, oy)}" fill="{fill}" stroke="{stroke or fill}" stroke-width="{fmt(width)}"/>')

    def palette(self, entries):
        """Each entry a fill and a line's width, and the line's own colour if it isn't the fill's."""
        for i, (colour, width, *line) in enumerate(entries):
            self.out.append(f'<circle id="{self.prefix}_palette_{i}" cx="640" cy="0" r="1" fill="{colour}" stroke="{line[0] if line else colour}" stroke-width="{fmt(width)}"/>')

    def text(self):
        assert self.nodes == set(range(len(self.nodes))), "node numbers must run from 0 without gaps"
        return f'<g id="{self.prefix}_panel">\n' + "\n".join(self.out) + "\n</g>\n"


def two_page_header(panel, first_node):
    """The SDK's two-page header: a black cover, eight stepped grey bars (nodes) and sixteen text slots."""
    p = panel.prefix
    panel.note("SDK two-page header: keep this block before machine artwork below y=38.")
    panel.out.append('<path d="M0,0 L480,0 L480,38 L0,38 Z" fill="#000000" stroke="none"/>')
    for k, grey in enumerate(("#000000", "#323232", "#4B4B4B", "#646464", "#7D7D7D", "#969696", "#AFAFAF", "#CDCDCD")):
        panel.nodes.add(first_node + k)
        panel.out.append(f'<path id="{p}_node_{first_node + k}" transform="matrix(1 0 0 1 {60 * k} 0)" d="M0,0 L60,0 L60,20 L0,20 Z" '
                         f'fill="{grey}" stroke="{grey}" stroke-width="0.5"/>')
    rows = ((0, 5, "10", ("#CBCBCB", "#CBCBCB", "#000000", "#000000"), 10), (4, 65, "17.4", ("#CBCBCB", "#CBCBCB", "#000000", "#000000"), 20),
            (8, 5, "33", ("#5A5A5A",) * 4, 10), (12, 65, "33", ("#707070",) * 4, 13))
    for first, x, y, fills, size in rows:
        for col in range(4):
            panel.out.append(f'<text id="{p}_text_{first + col}" transform="matrix(1 0 0 1 {x + 120 * col} {y})" fill="{fills[col]}" '
                             f'font-family="UniversNextPro-Light" font-size="{size}px">-</text>')


def turns(x):
    return math.sin(x * 2 * math.pi)


def dots(panel, y0, y1, level, step=8, skip=None):
    """Still halftone scenery: `level(x, y)` 0..1 gives no dot, a small grey one or a larger brighter one."""
    count = 0
    for y in range(y0, y1, step):
        for x in range(4, 480, step):
            k = level(x, y)
            if k <= 0.08 or (skip and skip(x, y)):
                continue
            n = 3 if k > 0.5 else 2
            panel.still(box(x - 1, y - 1, n, n), MID if k > 0.5 else DIM)
            count += 1
    return count
