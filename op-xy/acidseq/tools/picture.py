#!/usr/bin/env python3
"""Films Acid seq's Clawd page for the pictures folder with no OP-XY: the page's host test
(tests/display.cpp, given an argument) runs the player and the page through a short scene and
prints every frame; this script moves the artwork's nodes and texts to match, and a headless
browser (Playwright, from Node) takes the pictures. The font is a stand-in for the device's.

    python3 tools/picture.py <open-xy checkout>

Needs g++, Node with Playwright, and Pillow. Writes ../pictures/acidseq.gif and .png.
"""
import html
import json
import pathlib
import re
import subprocess
import sys
import tempfile

from PIL import Image

ROOT = pathlib.Path(__file__).resolve().parents[1]
FPS = 15
SHOOT = """
const { chromium } = require('playwright');
const fs = require('fs');
(async () => {
  const dir = process.argv[1], browser = await chromium.launch();
  const page = await browser.newPage({ viewport: { width: 480, height: 220 }, deviceScaleFactor: 2 });
  for (const name of fs.readdirSync(dir).filter(n => n.endsWith('.svg')).sort()) {
    await page.setContent('<body style="margin:0;background:#000">' + fs.readFileSync(dir + '/' + name, 'utf8') + '</body>');
    await page.screenshot({ path: dir + '/' + name.replace('.svg', '.png') });
  }
  await browser.close();
})();
"""


def picture(frame):
    art = (ROOT / "panel.svg.fragment").read_text().replace("UniversNextPro-Light", "Helvetica, Arial, sans-serif")
    palette = {int(i): (colour, width) for i, colour, width in
               re.findall(r'acidseq_palette_(\d+)" [^>]*fill="([^"]+)"[^>]*stroke-width="([^"]+)"', art)}

    def moved(match):
        tag, index = match.group(0), int(match.group(1))
        x, y, scale, cos, sin, shade, paint = frame["nodes"][index]
        a, b = scale * cos / 1024 ** 2, scale * sin / 1024 ** 2
        tag = re.sub(r'transform="[^"]*"', f'transform="matrix({a:.4f} {b:.4f} {-b:.4f} {a:.4f} {x / 1024:.2f} {y / 1024:.2f})"', tag)
        if paint and shade in palette:
            colour, width = palette[shade]
            tag = re.sub(r'stroke="[^"]*"', f'stroke="{colour}"', tag)
            tag = re.sub(r'stroke-width="[^"]*"', f'stroke-width="{width}"', tag)
            if paint == 2:
                tag = re.sub(r'fill="[^"]*"', f'fill="{colour}"', tag)
        return tag

    art = re.sub(r'<path id="acidseq_node_(\d+)"[^>]*>', moved, art)
    art = re.sub(r'(<text id="acidseq_text_(\d+)"[^>]*>)[^<]*', lambda m: m.group(1) + html.escape(frame["texts"][int(m.group(2))]), art)
    return f'<svg xmlns="http://www.w3.org/2000/svg" width="480" height="220" viewBox="0 0 480 220"><rect width="480" height="220" fill="#000"/>{art}</svg>'


def main():
    sdk = pathlib.Path(sys.argv[1]).resolve()
    with tempfile.TemporaryDirectory() as folder:
        scratch = pathlib.Path(folder)
        subprocess.run(["g++", "-std=c++17", "-O2", "-DOPXY_SDK_V2", "-DOPXY_PLAYER_FEATURES=14", "-I" + str(sdk / "sdk/include"), "-I" + str(ROOT),
                        str(ROOT / "tests/display.cpp"), "-o", str(scratch / "film")], check=True)
        film = [json.loads(line) for line in subprocess.run([str(scratch / "film"), "film"], check=True, capture_output=True, text=True).stdout.splitlines()]
        for n, frame in enumerate(film):
            (scratch / f"{n:04d}.svg").write_text(picture(frame))
        subprocess.run(["node", "-e", SHOOT, str(scratch)], check=True)
        shots = [Image.open(p).convert("P", palette=Image.ADAPTIVE, colors=32) for p in sorted(scratch.glob("*.png"))]
        out = ROOT.parent / "pictures"
        shots[0].save(out / "acidseq.gif", save_all=True, append_images=shots[1:], duration=1000 // FPS, loop=0)
        Image.open(scratch / "0090.png").save(out / "acidseq.png")
        Image.open(scratch / "0200.png").save(out / "acidseq-edit.png")
    print(len(film), "frames")


if __name__ == "__main__":
    main()
