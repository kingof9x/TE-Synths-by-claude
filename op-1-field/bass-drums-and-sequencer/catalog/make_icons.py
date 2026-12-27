#!/usr/bin/env python3
"""Makes each pack's picture for the open-field install page from the pack's own screen:
catalog/<id>/picture.png out of catalog/<id>/screen.png.

open-field's rules (docs/catalog.md, "A picture"): a PNG with transparency, exactly 5:4, at
most 600 x 480 and 100 KB, drawn for light mode (in dark mode the page turns dark lines
light and keeps colours). So the scene is cut from the screen, the black ground is made
clear, the greys and whites are turned over (white lines become black) and the colours are
kept: Clawd stays orange. The scene sits in the middle of a 5:4 picture.

    python3 catalog/make_icons.py            # every pack this repository holds

Needs Pillow.
"""
import colorsys
import pathlib

from PIL import Image

HERE = pathlib.Path(__file__).resolve().parent
# The scene on a 480 x 224 screen: left, top, right, bottom.
SCENES = {
    "clawd acid rain": (140, 22, 345, 165), "clawd macro osc": (130, 30, 350, 160), "clawd stretch": (60, 24, 420, 160),
    "clawd syncdelay": (20, 40, 420, 150), "clawd tape echo": (30, 28, 450, 152), "clawd spew": (25, 45, 275, 150),
    "clawd 808 bass": (120, 28, 360, 165), "clawd 808 drums": (95, 28, 465, 165), "clawd 909 drums": (105, 22, 385, 165), "clawd acid seq": (130, 37, 400, 160),
}


def turned(pixel):
    """Black to clear, greys turned over, colours kept."""
    r, g, b = pixel
    h, l, s = colorsys.rgb_to_hls(r / 255, g / 255, b / 255)
    if l < 0.07:
        return (0, 0, 0, 0)
    if s < 0.18:                                   # a grey or a white: dark on the light page
        v = round(255 * (1 - l) * 0.9)
        return (v, v, v, 255)
    return (r, g, b, 255)


def face(pixel):
    """Clawd's orange or the smiley's yellow."""
    return pixel in ((222, 117, 82), (246, 206, 57))


def inked(scene):
    """The scene for a light page. Black that the edge can reach is the ground and goes clear;
    a small patch of black shut inside Clawd's orange or the smiley's yellow (an eye, a mouth) is
    ink and stays black."""
    w, h = scene.size
    px = list(scene.get_flattened_data() if hasattr(scene, "get_flattened_data") else scene.getdata())
    out = [turned(p) for p in px]
    seen = [False] * (w * h)
    for start in range(w * h):
        if seen[start] or out[start][3]:
            continue
        patch, stack, edge, around = [], [start], False, []
        seen[start] = True
        while stack:
            at = stack.pop()
            patch.append(at)
            x, y = at % w, at // w
            edge = edge or x in (0, w - 1) or y in (0, h - 1)
            for nx, ny in ((x - 1, y), (x + 1, y), (x, y - 1), (x, y + 1)):
                n = ny * w + nx
                if not (0 <= nx < w and 0 <= ny < h):
                    continue
                if out[n][3]:
                    around.append(px[n])
                elif not seen[n]:
                    seen[n] = True
                    stack.append(n)
        if not edge and len(patch) <= 160 and all(face(p) for p in around):
            for at in patch:
                out[at] = (17, 17, 17, 255)
    image = Image.new("RGBA", scene.size)
    image.putdata(out)
    return image.crop(image.getbbox())             # no wider than what is drawn


def picture(name):
    screen = Image.open(HERE / name / "screen.png").convert("RGB").resize((480, 224), Image.NEAREST)
    out = inked(screen.crop(SCENES[name]))
    scene = out
    w, h = scene.size
    cw = max(w, -(-h * 5 // 4))
    cw += -cw % 5                                  # a width that makes 5:4 exactly
    ch = cw * 4 // 5
    canvas = Image.new("RGBA", (cw, ch), (0, 0, 0, 0))
    canvas.paste(out, ((cw - w) // 2, (ch - h) // 2))
    scale = 2 if cw * 2 <= 600 else 1
    canvas = canvas.resize((cw * scale, ch * scale), Image.NEAREST)
    assert canvas.size[0] * 4 == canvas.size[1] * 5 and canvas.size[0] <= 600, canvas.size
    canvas.save(HERE / name / "picture.png")
    size = (HERE / name / "picture.png").stat().st_size
    assert size <= 102400, size
    return canvas.size, size


if __name__ == "__main__":
    for name in SCENES:
        if (HERE / name / "screen.png").exists():
            print(name, *picture(name))
