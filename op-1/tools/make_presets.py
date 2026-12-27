#!/usr/bin/env python3
"""The five shared sounds of each synth as original OP-1 patch files: dist/presets/<folder>/<name>.aif.

    python3 tools/make_presets.py [OUT_DIR]

The same five sounds, by name, ship with each synth on the OP-1 Field and the OP-XY. Where the original OP-1 plugin
has other controls than the Field pack (acid rain has no separate drive, macro osc has eight models of its own), the sound is the
nearest one this plugin makes.

The file is the one op1r's own plugins ship (op1r-src synth_sdk/plugins/hollowsaint/presets.py, by Hundekraft and the
hollow_saint authors): an AIFC file (16-bit mono, 44.1 kHz, 'sowt') with an APPL chunk holding "op-1" + JSON and an
empty SSND chunk. A sound finds its plugin by the saved type name; knobs[4] holds 0x5300 alone, as a plugin file has
no fixed number. Every value stays inside the ranges that file gives for the factory sounds: outside them the firmware
imports the file as a plain sample.

Install: in disk mode (Shift + COM, then T3) copy a folder of dist/presets/ into the OP-1's synth/ folder.
"""
import json, math, struct, sys
from pathlib import Path

HERE = Path(__file__).resolve().parent.parent
RANGE_ADSR = [(64, 16320), (64, 16320), (0, 32767), (64, 16320)]
SELECTOR = 0x5300
FULL = 32767
BASS = (64, 8000, 32767, 2000)          # attack, decay, sustain, release
PAD = (7000, 12000, 30000, 10000)
KEYS = (64, 9000, 0, 6000)
CLIP = (64, 8000, 32767, 1500)


def k(x):
    return max(0, min(FULL, int(round(x * FULL))))


def expo(value, low, high):
    """Where `value` sits on a knob that runs from low to high in equal ratios."""
    return k(math.log(max(low, min(high, value)) / low) / math.log(high / low))


def acid(cutoff, reso, env, decay, wave, sub, ph, octave=0):
    """The Field's positions (0..1; cutoff 220 Hz..5.6 kHz, decay 0.2..2 s, pH 1 = clean) on this plugin's knobs
    (30 Hz..15 kHz, 40..640 ms, pH word 0 = clean). wave: 0 saw .. 1 square."""
    return ([expo(220 * (5600 / 220) ** cutoff, 30, 15360), k(reso), k(env), expo(200 * 10 ** decay, 40, 640)],
            [k(wave), k(sub), k(1 - ph)], BASS, octave)


def macro(model, timbre, color, tone, adsr, octave=0):
    names = ["saw sq", "super", "sync", "fold", "fm", "vowel", "pluck", "noise"]
    return [(names.index(model) * 2 + 1) * 32768 // 16, k(timbre), k(color), k(tone)], [0, 0, 0], adsr, octave


def stretch(start, end, semis, once, reverse, stretching):
    return ([k(start), k(end), k((semis + 24) / 48), k((120 - 40) / 200)],
            [FULL if once else 0, FULL if reverse else 0, FULL if stretching else 8192], CLIP, 0)


def kit(tune, decay, tone, snap):
    """A drum kit: tune in semitones, the rest 0 to 100. Full sustain and the longest release: the drums end by themselves."""
    return [k((tune + 12) / 24), k(decay / 100), k(tone / 100), k(snap / 100)], [0, 0, 0], (64, 16320, 32767, 16320), 0


def bass(punch, time, decay, drive, tone, click, sub):
    return [k(punch), k(decay), k(drive), k(tone)], [max(1, k(time)), k(click), k(sub)], (64, 16320, 32767, 2000), 0


# folder in synth/, the plugin's name (the saved type), its sounds
SOUNDS = [
    ("clawd acid rain", "clawd acid rain", [
        ("drizzle", acid(0.549, 0.275, 0.275, 0.427, 0, 0.3, 1.0)),
        ("bubble", acid(0.153, 0.916, 0.610, 0.214, 1, 0.1, 0.793)),
        ("glide", acid(0.336, 0.610, 0.549, 0.366, 0.5, 0.4, 0.855)),
        ("storm", acid(0.275, 0.885, 0.946, 0.122, 1, 0.3, 0.092)),
        ("sub drip", acid(0.092, 0.244, 0.366, 0.610, 0, 1, 1.0, octave=-1)),
    ]),
    ("clawd braids", "clawd braids", [             # this plugin's own eight models, not the Field's 47
        ("swarm", macro("super", 0.61, 0.70, 0.75, PAD)),
        ("bell", macro("fm", 0.45, 0.80, 0.85, KEYS)),
        ("fm bass", macro("fm", 0.37, 0.15, 0.55, BASS, octave=-1)),
        ("crushed", macro("fold", 0.85, 0.70, 1.0, (64, 9600, 26000, 4000))),
        ("clouds", macro("noise", 0.75, 0.35, 0.60, PAD)),
    ]),
    ("clawd stretch", "clawd stretch", [        # load a recording first: the red knob's press
        ("half speed", stretch(0.0, 1.0, -12, False, False, False)),
        ("octave up", stretch(0.0, 1.0, 12, False, False, True)),
        ("one shot", stretch(0.0, 1.0, 0, True, False, False)),
        ("slice", stretch(0.25, 0.5, 0, False, False, True)),
        ("back loop", stretch(0.0, 1.0, 0, False, True, True)),
    ]),
    ("clawd 808 bass", "clawd 808 bass", [
        ("short thump", bass(0.60, 0.20, 0.25, 0.10, 0.60, 0.40, 0.0)),
        ("dirty", bass(0.45, 0.35, 0.55, 0.85, 0.80, 0.15, 0.20)),
        ("sub only", bass(0.15, 0.20, 0.75, 0.0, 0.30, 0.0, 0.60)),
        ("kick bass", bass(0.90, 0.45, 0.40, 0.30, 0.75, 0.60, 0.0)),
        ("endless", bass(0.30, 0.30, 1.0, 0.15, 0.55, 0.05, 0.30)),
    ]),
    ("clawd 808 drums", "clawd 808 drums", [             # the whole kit at once here; the Field and the OP-XY set each kind of drum
        ("classic", kit(0, 50, 50, 50)),
        ("boom", kit(-3, 68, 43, 55)),
        ("tight", kit(1, 31, 57, 66)),
        ("electro", kit(3, 48, 66, 76)),
        ("dusty", kit(-1, 40, 29, 36)),
    ]),
    ("clawd 909 drums", "clawd 909 drums", [
        ("classic", kit(0, 50, 50, 50)),
        ("warehouse", kit(-2, 61, 48, 63)),
        ("tight", kit(1, 32, 57, 66)),
        ("rave", kit(3, 53, 66, 78)),
        ("dub", kit(-4, 55, 31, 36)),
    ]),
]


def ieee_extended(x):
    exp = int(math.floor(math.log2(x)))
    return struct.pack(">HQ", exp + 16383, int(x / 2 ** exp * 2 ** 63))


def chunk(cid, body):
    return cid + struct.pack(">I", len(body)) + body + (b"\0" if len(body) & 1 else b"")


def aifc(meta):
    comm = struct.pack(">hIh", 1, 0, 16) + ieee_extended(44100) + b"sowt" + b")Signed integer (little-endian) linear PCM"
    js = json.dumps(meta, separators=(",", ":"), sort_keys=True).encode() + b"\n"
    if len(js) & 1:
        js += b" "
    body = (chunk(b"FVER", bytes.fromhex("a2805140")) + chunk(b"COMM", comm) + chunk(b"APPL", b"op-1" + js)
            + chunk(b"SSND", struct.pack(">II", 0, 0)))
    return b"FORM" + struct.pack(">I", len(body) + 4) + b"AIFC" + body


def meta(kind, name, sound):
    knobs, words, adsr, octave = sound
    for i, v in enumerate(knobs + words):
        if not 0 <= v <= FULL:
            raise ValueError(f"{kind} {name}: word {i} = {v}")
    for i, (v, (lo, hi)) in enumerate(zip(adsr, RANGE_ADSR)):
        if not lo <= v <= hi:
            raise ValueError(f"{kind} {name}: adsr[{i}] = {v} is outside {lo}..{hi}")
    return {
        "adsr": list(adsr) + [2048, 5568, 4000, 4000],
        "fx_active": False,
        "fx_params": [8000] * 4 + [0, 0, 0, 0],
        "fx_type": "delay",
        "knobs": knobs + [SELECTOR] + words,
        "lfo_active": False,
        "lfo_params": [16000, 0, 0, 16000, 0, 0, 0, 0],
        "lfo_type": "tremolo",
        "name": name,
        "octave": octave,
        "synth_version": 2,
        "type": kind,
    }


def main():
    out = Path(sys.argv[1]) if len(sys.argv) == 2 else HERE / "dist" / "presets"
    for folder, kind, sounds in SOUNDS:
        (out / folder).mkdir(parents=True, exist_ok=True)
        for name, sound in sounds:
            (out / folder / (name + ".aif")).write_bytes(aifc(meta(kind, name, sound)))
        print(folder, [n for n, _ in sounds])


if __name__ == "__main__":
    main()
