#!/usr/bin/env python3
"""Films plugins' screens for the web page: the plugin's own sound and screen code runs on a computer while a beat or a
line plays, and its raster lines are drawn at twice the size.

    python3 build.py fetch
    python3 tools/film.py [plugin ...]      # writes ../docs/og/<plugin>.gif

Needs gcc, pycairo and Pillow.
"""
import json
import pathlib
import subprocess
import sys
import tempfile

import cairo
from PIL import Image

HERE = pathlib.Path(__file__).resolve().parents[1]
SDK = HERE / ".op1r" / "synth_sdk"
FRAMES, EACH = 130, 3                 # pictures, and screen updates (16 ms) between two of them
# The screens' own colours (common/clawd.h, common/fx.h), each also part way to black for the lines' soft edges.
INKS = Image.new("P", (1, 1))
INKS.putpalette([round(int(c[i:i + 2], 16) * part) for c in ("FFFFFF", "CDD0C2", "6F7173", "383A3C", "D97757", "4D9EFF", "00ED95", "FF3A5D",
                 "00784C", "A01F38", "27507F", "C9A271", "8A653C", "7AA4CC", "F5CF3A") for part in (1, .75, .5, .25) for i in (0, 2, 4)] + [0, 0, 0])
HEAD = '#include "harness/plugin_test.h"\n'
SYNTH = HEAD + """
extern const op1_engine_t ENGINE_NAME; extern const op1_screen_t SCREEN_NAME;
int main(void)
{
    static const int line[] = {LINE};
    enum { NOTES = sizeof line / sizeof *line };
    int16_t out[OP1_BLOCK];
    pt_init();
    memset(host_voice_mem, 0, sizeof host_voice_mem);
    SCREEN_NAME.init(0);
    for (int f = 0; f < FRAMES * EACH; f++) {
        const double t = f / (double)(FRAMES * EACH), turn = 6.2831853 * t;
        const int16_t k[8] = {KNOBS};
        (void)turn;
        for (int i = 0; i < 8; i++) host_knobs[0][i] = k[i];
        const int n = f / STEP;
        if (f % STEP == 0 && line[n % NOTES] >= 0) {
            for (int i = 0; i < 128; i++) host_pitch_inc[i] = pt_inc(line[n % NOTES], OP1_VOICE_RATE);
            host_voice_vel[n % VOICES] = 127 << 8;
            ENGINE_NAME.note_on(OP1_VOICE(n % VOICES), k);
        }
        if (VOICES == 1 && f % STEP == STEP * 3 / 4 && ENGINE_NAME.note_off) ENGINE_NAME.note_off(OP1_VOICE(0));
        for (int b = 0; b < 11; b++) for (int v = 0; v < VOICES; v++) if (n >= v) ENGINE_NAME.render(OP1_VOICE(v), out, k);
        pt_frame_start();
        SCREEN_NAME.update(0, 16);
        if (f % EACH == 0) pt_frame("");
    }
}
"""
EFFECT = HEAD + """#include "../../common/fx_test.h"
extern const op1_fx_t FX_NAME; extern const op1_screen_t SCREEN_NAME;
int main(void)
{
    static const int16_t k[8] = {KNOBS};
    pt_init();
    fx_host_beat.len = 22050 << 14;
    fx_host_beat.step = 0x100000;
    fx_host_pos = OP1_FX_MASTER;
    for (int i = 0; i < 8; i++) host_fx_knobs[0][i] = k[i];
    FX_NAME.init(OP1_FX_MASTER);
    SCREEN_NAME.init(0);
    for (int f = 0; f < FRAMES * EACH; f++) {
        pt_fx_run(&FX_NAME, OP1_FX_MASTER, host_fx_knobs[0], 11, f % 125 == 0 || f % 125 == 94 ? 16000 : 0);
        pt_frame_start();
        SCREEN_NAME.update(0, 16);
        if (f % EACH == 0) pt_frame("");
    }
}
"""
KIT = "16384, 16384, 16384, 16384, 0, 0, 0, 0"
PLUGINS = {
    "acidrain": (SYNTH, {"LINE": "36, 36, 48, 39, 36, 43, 36, 46", "STEP": "24", "VOICES": "1", "KNOBS":
                         "(int16_t)(12000 + 9000 * (1 - cos(turn))), 22000, (int16_t)(18000 + 9000 * sin(turn)), 11000, 0, 0, 0, 0"}),
    "bass808": (SYNTH, {"LINE": "45, -1, 45, 48, -1, 52, 50, -1", "STEP": "36", "VOICES": "1", "KNOBS":
                        "20000, 18000, (int16_t)(12000 + 6000 * sin(turn)), 24000, 0, 0, 0, 0"}),
    "macroosc": (SYNTH, {"LINE": "48, 60, 55, 51, 48, 63, 58, 46", "STEP": "24", "VOICES": "1", "KNOBS":
                         "(int16_t)((int)(t * 8) * 4096 + 1000), (int16_t)(16384 - 14000 * cos(2 * turn)), (int16_t)(16384 - 14000 * cos(3 * turn)), 26000, 0, 0, 0, 0"}),
    "drums808": (SYNTH, {"LINE": "53, 60, 66, 60, 55, 60, 70, 53, 53, 60, 66, 62, 55, 58, 68, 56, 53, 60, 65, 67, 55, 69, 66, 60, 53, 63, 61, 59, 73, 58, 64, -1",
                         "STEP": "12", "VOICES": "6", "KNOBS": KIT}),
    "drums909": (SYNTH, {"LINE": "53, 60, 62, 60, 55, 60, 62, 53, 53, 60, 62, 66, 58, 60, 62, 56, 53, 60, 62, 60, 55, 60, 62, 66, 53, 63, 61, 59, 73, 58, 64, -1",
                         "STEP": "12", "VOICES": "6", "KNOBS": KIT}),
    "syncdelay": (EFFECT, {"KNOBS": "22937, 20000, 32767, 13000, 0, 0, 0, 0"}),
    "tapeecho": (EFFECT, {"KNOBS": "22937, 22000, 16384, 13000, 0, 0, 0, 0"}),
}


def film(name, scratch):
    text, words = PLUGINS[name]
    for word, value in {**words, "FRAMES": str(FRAMES), "EACH": str(EACH), "NAME": name}.items():
        text = text.replace(word, value)
    folder = HERE / "plugins" / name
    program = folder / "_film.c"
    program.write_text(text)
    try:
        sources = json.loads((folder / "plugin.json").read_text())["sources"]
        subprocess.run(["cc", "-O2", "-w", "-DOP1_HOST", "-I", str(SDK), str(program), *(str(folder / s) for s in sources), "-lm", "-o", str(scratch / "film")], check=True)
        out = subprocess.run([str(scratch / "film")], check=True, capture_output=True, text=True).stdout
    finally:
        program.unlink()
    return [json.loads(line)["lines"] for line in out.splitlines() if line.startswith("{")]


def draw(lines):
    surface = cairo.ImageSurface(cairo.FORMAT_RGB24, 640, 320)
    ctx = cairo.Context(surface)
    ctx.scale(2, 2)
    for x0, y0, x1, y1, w, (r, g, b, _) in lines:
        ctx.set_source_rgb(r / 255, g / 255, b / 255)
        ctx.set_line_width(w / 1024)
        ctx.move_to(x0 / 1024, y0 / 1024)
        ctx.line_to(x1 / 1024, y1 / 1024)
        ctx.stroke()
    return Image.frombuffer("RGB", (640, 320), bytes(surface.get_data()), "raw", "BGRX", surface.get_stride(), 1)


def main():
    for name in sys.argv[1:] or PLUGINS:
        with tempfile.TemporaryDirectory() as folder:
            shots = [draw(lines).quantize(palette=INKS, dither=Image.Dither.NONE) for lines in film(name, pathlib.Path(folder))]
        shots[0].save(HERE.parent / "docs" / "og" / f"{name}.gif", save_all=True, append_images=shots[1:], duration=16 * EACH, loop=0)
        print(name, len(shots), "pictures")


if __name__ == "__main__":
    main()
