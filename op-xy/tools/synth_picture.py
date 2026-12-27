#!/usr/bin/env python3
"""Films a synth's Clawd screen for the pictures folder, as fx_picture.py does the effects': the machine's own screen
code runs on a computer while notes play and its knobs turn, and its frames, reshaped outlines and texts included, are
drawn onto the artwork. The lettering is not the OP-XY's.

    python3 tools/synth_picture.py <open-xy checkout> [macroosc acidrain]

Needs what fx_picture.py needs. Writes pictures/op-xy-<machine>.gif.
"""
import json
import pathlib
import re
import subprocess
import sys
import tempfile

from PIL import Image

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from fx_picture import FPS, HERE, SHOOT, picture  # noqa: E402

SECONDS = 8
# For each machine: its eight slots at frame f of `all` (C++; knob(0..1), turn(times) 0..1 and back that many times).
MACHINES = {
    "macroosc": "static_cast<i32>(((f * 5 / all) * 9 + 3) * 45691141u), knob(0.1 + 0.8 * turn(2)), knob(0.1 + 0.8 * turn(3)), knob(0.1), "
                "knob(f * 5 / all == 3 ? 0.6 : 0), full, full, knob(0.2)",
    "acidrain": "knob(0.15 + 0.6 * turn(2)), knob(0.3 + 0.6 * turn(3)), knob(0.2 + 0.7 * turn(1)), knob(0.35 + 0.4 * turn(2)), "
                "0, 0, full, knob(0.25 + 0.7 * turn(1))",
}
PROGRAM = """
#include "../display.cpp"
#include <cmath>
#include <cstdio>
using opxy::i32; using opxy::u32;
int main() {
    static NAME::DisplayState state;
    static NAME::Frame frame;
    const i32 full = 0x7fffffff;
    const u32 all = FPS * SECONDS;
    opxy::draw::Input input = {};
    input.track = 1;
    input.elapsed = 1024 / FPS;
    for (u32 i = 0; i < 4; ++i) input.shown[i] = static_cast<opxy::u8>(i);
    NAME::display_reset(state);
    for (u32 f = 0; f < all; ++f) {
        const auto knob = [](double v) { return static_cast<i32>(v * 2147483647.0); };
        const auto turn = [&](double times) { return 0.5 - 0.5 * std::cos(6.283185 * times * f / all); };
        const i32 slots[8] = {SLOTS};
        (void)knob; (void)turn; (void)full;
        for (u32 i = 0; i < 8; ++i) input.slots[i] = slots[i];
        for (u32 i = 0; i < 4; ++i) input.parameters[i] = slots[i];
        const bool started = f % 8 == 0;
        if (started) ++input.note_on_serial;
        input.held_notes = f % 8 < 6;
        NAME::display(state, INPUT, frame);
        std::printf("{\\"nodes\\":[");
        for (u32 i = 0; i < NAME::Frame::node_count; ++i) {
            const auto& node = frame.nodes[i];
            std::printf("%s[%d,%d,%d,%d,%d,%u,%u]", i ? "," : "", node.x, node.y, node.scale, node.cos, node.sin, node.shade, static_cast<unsigned>(node.paint));
        }
        std::printf("],\\"paths\\":[");
        for (u32 p = 0; p < NAME::Frame::path_count; ++p) {
            std::printf("%s[", p ? "," : "");
            for (u32 i = 0; i < NAME::Frame::point_count; ++i) std::printf("%s[%d,%d]", i ? "," : "", frame.paths[p].points[i].x, frame.paths[p].points[i].y);
            std::printf("]");
        }
        std::printf("],\\"texts\\":[");
        for (u32 t = 0; t < NAME::Frame::text_count; ++t)
            std::printf("%s[%d,%d,%d,\\"%s\\"]", t ? "," : "", frame.texts[t].x, frame.texts[t].y, frame.texts[t].scale, frame.texts[t].chars);
        std::printf("]}\\n");
    }
}
"""


def film(sdk, name, scratch):
    machine = HERE / name
    subprocess.run([sys.executable, str(sdk / "sdk.py"), "definition", "generate", "--machine", str(machine)], check=True, capture_output=True)
    program = machine / "tests" / "_film.cpp"
    # A machine made for the SDK before 2.0 takes the plain input.
    given = "opxy::SynthScreenInput(input, started, {}, {}, {})" if "SynthScreenInput" in (machine / "display.cpp").read_text() else "input"
    program.write_text(PROGRAM.replace("NAME", name).replace("SLOTS", MACHINES[name]).replace("INPUT", given).replace("FPS", str(FPS)).replace("SECONDS", str(SECONDS)))
    try:
        subprocess.run(["g++", "-std=c++17", "-O2", "-DOPXY_SDK_V2=1", "-DOPXY_PLAYER_FEATURES=0", "-I" + str(sdk / "sdk/include"),
                        "-I" + str(machine / ".opxy/generated"), "-I" + str(machine), "-I" + str(machine / "optimized"), "-I" + str(machine / "vendor"),
                        str(program), "-o", str(scratch / "film")], check=True)
        return [json.loads(line) for line in subprocess.run([str(scratch / "film")], check=True, capture_output=True, text=True).stdout.splitlines()]
    finally:
        program.unlink()


def drawn(name, frame):
    """The artwork with one frame's nodes, outlines and texts in it, and no stand-in header."""
    svg = re.sub(r'<rect width="480" height="38" fill="#000"/>.*(?=</svg>)', "", picture(name, frame["nodes"]))
    for p, points in enumerate(frame["paths"]):
        d = "M" + " L".join(f"{x / 1024:.2f},{y / 1024:.2f}" for x, y in points) + " Z"
        svg = re.sub(r'(<path id="' + name + rf'_node_{p}"[^>]* d=")[^"]*', lambda m: m.group(1) + d, svg)
    for t, (x, y, scale, value) in enumerate(frame["texts"]):
        svg = re.sub(r'(<text id="' + name + rf'_text_{t}" transform=")[^"]*("[^>]*>)[^<]*',
                     lambda m: f"{m.group(1)}matrix({scale / 1024:.4f} 0 0 {scale / 1024:.4f} {x / 1024:.2f} {y / 1024:.2f}){m.group(2)}{value}", svg)
    return svg.replace("UniversNextPro-Light", "Helvetica, Arial, sans-serif")


def main():
    sdk = pathlib.Path(sys.argv[1]).resolve()
    picture_of = __import__("fx_picture").MACHINES
    for name in sys.argv[2:] or MACHINES:
        picture_of[name] = (None, None, [""] * 4)
        with tempfile.TemporaryDirectory() as folder:
            scratch = pathlib.Path(folder)
            shot = film(sdk, name, scratch)
            for n, frame in enumerate(shot):
                (scratch / f"{n:04d}.svg").write_text(drawn(name, frame))
            subprocess.run(["node", "-e", SHOOT, str(scratch)], check=True)
            shots = [Image.open(p).convert("P", palette=Image.ADAPTIVE, colors=32) for p in sorted(scratch.glob("*.png"))]
            shots[0].save(HERE / "pictures" / f"op-xy-{name}.gif", save_all=True, append_images=shots[1:], duration=1000 // FPS, loop=0)
        print(name, len(shot), "frames")


if __name__ == "__main__":
    main()
