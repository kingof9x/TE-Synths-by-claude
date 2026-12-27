"""Clawd, and the tables the Clawd screens share, for each machine's tools/make_panel.py.

Clawd is boxes on a grid of `s` pixels: a body 12 wide and 8 tall, an arm either
side, four legs and two eyes. Everything that moves with the body is a node with the
same pivot (the feet), so the parts can't drift apart on the device.
"""
import math

from pixelart import BLACK, CLAWD, box, outline


def body_boxes(feet, s, legs=True, arms=(True, True)):
    """Clawd's body as boxes: `feet` is the middle of the ground under the legs."""
    fx, fy = feet
    bx, by = fx - 6 * s, fy - 10 * s
    boxes = [(bx, by, 12 * s, 8 * s)]
    if arms[0]:
        boxes.append((bx - 2 * s, by + 4 * s, 2 * s, 2 * s))
    if arms[1]:
        boxes.append((bx + 12 * s, by + 4 * s, 2 * s, 2 * s))
    if legs:
        boxes += [(bx + q * s, by + 8 * s, s, 2 * s) for q in (1, 3, 8, 10)]
    return boxes


def clawd(panel, node, feet, s, legs=True, arms=(True, True), shut=True):
    """Adds Clawd as nodes from `node` on: the body, two open eyes and (with `shut`) two shut ones.

    Returns the next free node number. With `legs` False the legs are left for the
    caller to draw as still artwork behind the body, so a dip hides more of them.
    """
    fx, fy = feet
    bx, by = fx - 6 * s, fy - 10 * s
    panel.node(node, outline(body_boxes(feet, s, legs, arms), s / 2), feet, CLAWD)
    for k, q in enumerate((2, 9)):
        ex, ey = bx + q * s, by + 2 * s
        panel.node(node + 1 + k, box(ex, ey, s, 2 * s), feet, BLACK)
        if shut:
            panel.node(node + 3 + k, box(ex - s / 2, ey + s, 2 * s, s / 2), feet, BLACK, hidden=True)
    return node + (5 if shut else 3)


def still_legs(panel, feet, s):
    """Legs as still artwork, reaching up behind the body."""
    fx, fy = feet
    bx, by = fx - 6 * s, fy - 10 * s
    for q in (1, 3, 8, 10):
        panel.still(box(bx + q * s, by + 6 * s, s, 4 * s), CLAWD)


def oval_boxes(rx, ry, step=3):
    """A stepped oval about (0, 0), as rows of boxes on a grid of `step`."""
    rows = []
    for j in range(-ry // step, ry // step):
        y = (j + 0.5) * step
        half = math.floor(rx * math.sqrt(max(0.0, 1 - (y / ry) ** 2)) / step) * step
        if half:
            rows.append((-half, j * step, 2 * half, step))
    return rows


def sine_table_h(namespace, size=1024):
    """A whole sine in Q15, `size` entries and one more to interpolate into."""
    values = [round(32767 * math.sin(2 * math.pi * i / size)) for i in range(size + 1)]
    rows = "\n".join("    " + ", ".join(f"{v}" for v in values[i:i + 16]) + "," for i in range(0, size + 1, 16))
    return f"""// A whole sine, Q15: {size} steps and one more to interpolate into.
const opxy::i16 sine_table[{size + 1}] = {{
{rows}
}};
"""
