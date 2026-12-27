#!/usr/bin/env python3
"""Films the tempo effects' Clawd pages for the pictures folder, with no OP-XY and no browser
preview: a small host program runs the effect's own sound and page code on a test beat and
prints every frame's nodes; this script moves the artwork's nodes to match, and a headless
browser (Playwright, from Node) takes the pictures. The header is a stand-in: on the device
the SDK draws it.

    python3 tools/fx_picture.py <open-xy checkout> [machine ...]

Needs g++, Node with Playwright, and Pillow. Writes pictures/<machine>.gif and .png.
"""
import json
import pathlib
import re
import subprocess
import sys
import tempfile

from PIL import Image

HERE = pathlib.Path(__file__).resolve().parents[1]
FPS, SECONDS = 15, 8
# For each machine: the four control words, the input (C++, from frame n), the tempo and the header's captions.
MACHINES = {
    "syncdelay": ("length(5), knob(0.6), knob(1), full", "click(n, 22050)", ["time 1/8.", "feedback 60", "spread 99", "dry 99"]),
    "tapeecho": ("length(5), knob(0.6), knob(0.5), full", "click(n, 22050)", ["time 1/8.", "feedback 60", "tone 50", "dry 99"]),
    "spew": ("knob(0.5), knob(0.55), choice(7, 15), full", "(n < 44100 * 6 ? int((n % 22050 < 11025 ? 22000 : 9000) * (1 - n % 11025 / 11025.0) * (n % 100 < 50 ? 1 : -1)) : 0)", ["chaos 50", "feedback 55", "rate 1/16", "dry 99"]),
}
PROGRAM = """
#include "../fx.cpp"
#include "../display.cpp"
#include "fx_check.h"
using namespace fx_check;
int main() {
    static NAME::DisplayState state;
    static NAME::Frame frame;
    Send<NAME::State> send(NAME::kBufferWords);
    const i32 controls[4] = {CONTROLS};
    opxy::draw::Input input = {};
    for (u32 i = 0; i < 4; ++i) { send.parameters[i] = input.slots[i] = input.parameters[i] = controls[i]; input.shown[i] = static_cast<opxy::u8>(i); }
    input.track = 14;
    input.elapsed = 1024 / FPS;
    NAME::display_reset(state);
    for (u32 f = 0; f < FPS * SECONDS; ++f) {
        send.run(NAME::process, 44100 / FPS, [](u32 n, u32) { return SOURCE; });
        u32 words[snapshot_words];
        for (u32 i = 0; i < snapshot_words; ++i) words[i] = send.words[i];
        opxy::ScreenAudio audio = {};
        audio.words = {words, snapshot_words};
        NAME::display(state, opxy::EffectScreenInput(input, false, audio, {}, {}), frame);
        std::printf("{\\"nodes\\":[");
        for (u32 i = 0; i < NAME::Frame::node_count; ++i) {
            const auto& node = frame.nodes[i];
            std::printf("%s[%d,%d,%d,%d,%d,%u,%u]", i ? "," : "", node.x, node.y, node.scale, node.cos, node.sin, node.shade, static_cast<unsigned>(node.paint));
        }
        std::printf("],\\"paths\\":[");
#ifdef PATHS
        for (u32 p = 0; p < NAME::Frame::path_count; ++p) {
            std::printf("%s[", p ? "," : "");
            for (u32 i = 0; i < NAME::Frame::point_count; ++i) std::printf("%s[%d,%d]", i ? "," : "", frame.paths[p].points[i].x, frame.paths[p].points[i].y);
            std::printf("]");
        }
#endif
        std::printf("]}\\n");
    }
}
"""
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


def frames(sdk, name, scratch):
    controls, source, _ = MACHINES[name]
    machine = HERE / name
    subprocess.run([sys.executable, str(sdk / "sdk.py"), "definition", "generate", "--machine", str(machine)], check=True, capture_output=True)
    program = machine / "tests" / "_film.cpp"
    text = PROGRAM.replace("NAME", name).replace("CONTROLS", controls).replace("SOURCE", source)
    program.write_text(text.replace("FPS", str(FPS)).replace("SECONDS", str(SECONDS)))
    try:
        binary = scratch / (name + "-film")
        subprocess.run(["g++", "-std=c++17", "-O2", *(["-DPATHS"] if json.loads((machine / "definition.json").read_text())["resources"]["display"]["paths"] else []), "-DOPXY_SDK_V2=1", "-DOPXY_PLAYER_FEATURES=0", "-I" + str(sdk / "sdk/include"), "-I" + str(machine / ".opxy/generated"),
                        "-I" + str(machine), str(program), "-o", str(binary)], check=True)
        out = subprocess.run([str(binary)], check=True, capture_output=True, text=True).stdout
    finally:
        program.unlink()
    return [json.loads(line) for line in out.splitlines()]


def picture(name, frame):
    """The artwork with its nodes where one frame put them."""
    art = (HERE / name / "panel.svg.fragment").read_text()
    nodes = frame["nodes"]
    for p, points in enumerate(frame["paths"]):             # the outlines the page reshapes are its first nodes
        d = "M" + " L".join(f"{x / 1024:.2f},{y / 1024:.2f}" for x, y in points) + " Z"
        art = re.sub(r'(<path id="' + name + rf'_node_{p}"[^>]* d=")[^"]*', lambda m: m.group(1) + d, art)
    palette = {int(i): (colour, line, width) for i, colour, line, width in
               re.findall(name + r'_palette_(\d+)" [^>]*fill="([^"]+)"[^>]*stroke="([^"]+)"[^>]*stroke-width="([^"]+)"', art)}

    def moved(match):
        tag, index = match.group(0), int(match.group(1))
        x, y, scale, cos, sin, shade, paint = nodes[index]
        a, b = scale * cos / 1024 ** 2, scale * sin / 1024 ** 2
        tag = re.sub(r'transform="[^"]*"', f'transform="matrix({a:.4f} {b:.4f} {-b:.4f} {a:.4f} {x / 1024:.2f} {y / 1024:.2f})"', tag)
        if paint and shade in palette:
            colour, line, width = palette[shade]
            tag = re.sub(r'stroke="[^"]*"', f'stroke="{line}"', tag)
            tag = re.sub(r'stroke-width="[^"]*"', f'stroke-width="{width}"', tag)
            if paint == 2:
                tag = re.sub(r'fill="[^"]*"', f'fill="{colour}"', tag)
        return tag

    art = re.sub(r'<path id="' + name + r'_node_(\d+)"[^>]*>', moved, art)
    head = '<rect width="480" height="38" fill="#000"/>' + "".join(
        f'<rect x="{120 * i}" width="120" height="20" fill="{grey}"/>'
        f'<text x="{120 * i + 5}" y="14" fill="{ink}" font-family="Helvetica, Arial, sans-serif" font-size="11">{caption}</text>'
        for i, (caption, grey, ink) in enumerate(zip(MACHINES[name][2], ("#000000", "#4B4B4B", "#7D7D7D", "#AFAFAF"), ("#CBCBCB", "#CBCBCB", "#000", "#000"))))
    return f'<svg xmlns="http://www.w3.org/2000/svg" width="480" height="220" viewBox="0 0 480 220"><rect width="480" height="220" fill="#000"/>{art}{head}</svg>'


def main():
    sdk = pathlib.Path(sys.argv[1]).resolve()
    for name in sys.argv[2:] or MACHINES:
        with tempfile.TemporaryDirectory() as folder:
            scratch = pathlib.Path(folder)
            film = frames(sdk, name, scratch)
            for n, frame in enumerate(film):
                (scratch / f"{n:04d}.svg").write_text(picture(name, frame))
            subprocess.run(["node", "-e", SHOOT, str(scratch)], check=True)
            shots = [Image.open(p).convert("RGB") for p in sorted(scratch.glob("*.png"))]
            inks = shots[len(shots) // 3].quantize(32)              # one palette for all, or still parts flicker and the file grows
            shots = [shot.quantize(palette=inks, dither=Image.Dither.NONE) for shot in shots]
            shots[0].save(HERE / "pictures" / f"{name}.gif", save_all=True, append_images=shots[1:], duration=1000 // FPS, loop=0)
            Image.open(scratch / f"{len(film) // 3:04d}.png").save(HERE / "pictures" / f"{name}.png")
        print(name, len(film), "frames")


if __name__ == "__main__":
    main()
