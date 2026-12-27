#!/usr/bin/env python3
"""Films the drum kits' Clawd screens for the pictures folder, as fx_picture.py does the effects': the kit's own screen
code plays a beat across the kit on a computer and its frames are drawn onto the artwork. The header is a stand-in.

    python3 tools/machine_picture.py <open-xy checkout> [drums808 | drums909 ...] [--stills FOLDER]

With --stills, a picture of every key as it is struck goes into FOLDER instead. Needs what fx_picture.py needs.
"""
import json
import pathlib
import subprocess
import sys
import tempfile

from PIL import Image

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import fx_picture  # noqa: E402
from fx_picture import FPS, HERE, SHOOT, picture  # noqa: E402

# A bar and a half of 16ths at 15 frames a second, two frames a step: the key each step plays, -1 a rest.
BEATS = {
    "drums808": [0, 7, 13, 7, 2, 7, 17, 0, 0, 7, 13, 9, 2, 5, 15, 3, 0, 7, 12, 14, 2, 16, 13, 7, 0, 10, 8, 6, 20, 5, 11, -1, -1, -1, -1, -1],
    "drums909": [0, 7, 9, 7, 2, 7, 9, 0, 0, 7, 9, 13, 5, 7, 9, 3, 0, 7, 9, 7, 2, 7, 9, 13, 0, 10, 8, 6, 20, 5, 11, -1, -1, -1, -1, -1],
}
PROGRAM = """
#include "../display.cpp"
#include <cstdio>
#include <cstring>
using opxy::i32; using opxy::u32;
int main() {
    static NAME::DisplayState state;
    static NAME::Frame frame;
    static const int beat[] = {BEAT};
    opxy::draw::Input input = {};
    input.track = 1;
    input.elapsed = 1024 / FPS;
    for (u32 i = 0; i < 8; ++i) input.slots[i] = input.trigger_controls[i] = 0x40000000;
    for (u32 i = 0; i < 4; ++i) { input.parameters[i] = input.slots[i]; input.shown[i] = static_cast<opxy::u8>(i); }
    NAME::display_reset(state);
    NAME::display(state, opxy::KitScreenInput(input, false, {}, {}, {}), frame);
    for (u32 f = 0; f < 2 * sizeof beat / sizeof *beat; ++f) {
        const int key = f & 1 ? -1 : beat[f / 2];
        if (key >= 0) { ++input.note_serial; input.trigger_key = 53 + key; input.trigger_model = key; input.selected_key = static_cast<opxy::u8>(key); }
        NAME::display(state, opxy::KitScreenInput(input, key >= 0, {}, {}, {}), frame);
        std::printf("[[");
        for (u32 i = 0; i < NAME::Frame::node_count; ++i) {
            const auto& node = frame.nodes[i];
            std::printf("%s[%d,%d,%d,%d,%d,%u,%u]", i ? "," : "", node.x, node.y, node.scale, node.cos, node.sin, node.shade, static_cast<unsigned>(node.paint));
        }
        std::printf("],\\"%s\\"]\\n", state.piece < 99 ? NAME::sounds[state.model].name : "");
    }
}
"""


def film(sdk, name, beat, scratch):
    machine = HERE / name
    subprocess.run([sys.executable, str(sdk / "sdk.py"), "definition", "generate", "--machine", str(machine)], check=True, capture_output=True)
    program = machine / "tests" / "_film.cpp"
    program.write_text(PROGRAM.replace("NAME", name).replace("FPS", str(FPS)).replace("BEAT", ", ".join(map(str, beat))))
    try:
        subprocess.run(["g++", "-std=c++17", "-O2", "-DOPXY_SDK_V2=1", "-DOPXY_PLAYER_FEATURES=0", "-I" + str(sdk / "sdk/include"),
                        "-I" + str(machine / ".opxy/generated"), "-I" + str(machine), str(program), "-o", str(scratch / "film")], check=True)
        return [json.loads(line) for line in subprocess.run([str(scratch / "film")], check=True, capture_output=True, text=True).stdout.splitlines()]
    finally:
        program.unlink()


def main():
    args = sys.argv[1:]
    stills = pathlib.Path(args.pop(args.index("--stills") + 1)) if "--stills" in args else None
    names = [a for a in args[1:] if a != "--stills"] or list(BEATS)
    for name in names:
        fx_picture.MACHINES[name] = (None, None, ["tune 50", "decay 50", "tone 50", "snap 50"])
        beat = [k for key in range(24) for k in [key] + [-1] * 9] if stills else BEATS[name]
        with tempfile.TemporaryDirectory() as folder:
            scratch = pathlib.Path(folder)
            shot = film(pathlib.Path(args[0]).resolve(), name, beat, scratch)
            if stills:
                shot = shot[1::20]
            for n, (nodes, text) in enumerate(shot):
                svg = picture(name, nodes).replace(">-</text>", ">" + text + "</text>").replace('height="38" fill="#000"', 'height="20" fill="#000"')
                (scratch / f"{n:04d}.svg").write_text(svg)
            subprocess.run(["node", "-e", SHOOT, str(scratch)], check=True)
            files = sorted(scratch.glob("*.png"))
            if stills:
                stills.mkdir(parents=True, exist_ok=True)
                for p in files:
                    Image.open(p).save(stills / f"{name}-{int(p.stem) + 1:02d}.png")
            else:
                shots = [Image.open(p).convert("P", palette=Image.ADAPTIVE, colors=32) for p in files]
                shots[0].save(HERE / "pictures" / f"op-xy-{name[5:]}-drums.gif", save_all=True, append_images=shots[1:], duration=1000 // FPS, loop=0)
        print(name, len(shot), "pictures")


if __name__ == "__main__":
    main()
