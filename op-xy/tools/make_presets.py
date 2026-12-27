#!/usr/bin/env python3
"""Write the five shared sounds of each synth as OP-XY presets (<machine>/presets/<name>.json).

    python3 op-xy/tools/make_presets.py <open-xy checkout>

The same five sounds, by name, ship with each synth on the OP-1 Field and the original OP-1. A value here is the
control's position from 0 to 1, as on the Field (knob value / 32767); a choice is its number. Each file is the SDK's
own init preset for the machine with the eight engine words, the play mode and the octave replaced, so it stays a
preset the SDK accepts. Run it again after changing a machine's controls.
"""
import json, math, sys
from pathlib import Path

HERE = Path(__file__).resolve().parent.parent
MODELS = ("csaw mrph swsq fold buzz sqsb swsb sqsy swsy saw3 sqr3 tri3 sin3 ring swrm comb toy zlpf zpkf zbpf zhpf vosm vowl "
          "vfof harm fm fbfm wtfm pluk bowd blow flut bell drum kick cymb snar wtbl wmap wlin wtx4 nois twnq clkn clou prtc qpsk").split()


def model(name):
    return ("choice", MODELS.index(name), len(MODELS))


def pick(n, of):
    return ("choice", n, of)


# machine: [(name, the eight controls in the machine's order, play mode, octave)]
SOUNDS = {
    "acidrain": [   # cutoff, reso, env mod, decay, wave, sub, ph, drive
        ("drizzle", [0.549, 0.275, 0.275, 0.427, 0.0, 0.30, 1.0, 0.25], "legato", 0),
        ("bubble", [0.153, 0.916, 0.610, 0.214, 1.0, 0.10, 0.793, 0.25], "legato", 0),
        ("glide", [0.336, 0.610, 0.549, 0.366, 0.5, 0.40, 0.855, 0.25], "legato", 0),
        ("storm", [0.275, 0.885, 0.946, 0.122, 1.0, 0.30, 0.092, 0.50], "legato", 0),
        ("sub_drip", [0.092, 0.244, 0.366, 0.610, 0.0, 1.0, 1.0, 0.35], "legato", -1),
    ],
    "macroosc": [   # model, timbre, color, fm ratio, fm depth, bits, rate, drift
        ("swarm", [model("swrm"), 0.610, 0.427, 0.0909, 0.0, 1.0, 1.0, 0.122], "poly", 0),
        ("bell", [model("bell"), 0.427, 0.549, 0.0909, 0.0, 1.0, 1.0, 0.0], "poly", 0),
        ("fm_bass", [model("fm"), 0.366, 0.275, 0.0909, 0.0, 1.0, 1.0, 0.0], "mono", -1),
        ("crushed", [model("fold"), 0.671, 0.5, 0.0909, 0.0, 0.275, 0.366, 0.0], "poly", 0),
        ("clouds", [model("clou"), 0.549, 0.671, 0.0909, 0.0, 1.0, 1.0, 0.244], "poly", 0),
    ],
    "stretch": [    # start, end, pitch (-24..24), tempo (40..240), play (loop once), reverse (off on), mode (stretch repitch)
        ("half_speed", [0.0, 1.0, 0.25, 0.4, pick(0, 2), pick(0, 2), pick(1, 2), 0.0], "poly", 0),
        ("octave_up", [0.0, 1.0, 0.75, 0.4, pick(0, 2), pick(0, 2), pick(0, 2), 0.0], "poly", 0),
        ("one_shot", [0.0, 1.0, 0.5, 0.4, pick(1, 2), pick(0, 2), pick(1, 2), 0.0], "poly", 0),
        ("slice", [0.25, 0.5, 0.5, 0.4, pick(0, 2), pick(0, 2), pick(0, 2), 0.0], "poly", 0),
        ("back_loop", [0.0, 1.0, 0.5, 0.4, pick(0, 2), pick(1, 2), pick(0, 2), 0.0], "poly", 0),
    ],
    "bass808": [    # punch, time, decay, drive, tone, click, sub, hold
        ("short_thump", [0.60, 0.20, 0.25, 0.10, 0.60, 0.40, 0.0, 0.0], "mono", 0),
        ("dirty", [0.45, 0.35, 0.55, 0.85, 0.80, 0.15, 0.20, 0.0], "mono", 0),
        ("sub_only", [0.15, 0.20, 0.75, 0.0, 0.30, 0.0, 0.60, 0.0], "mono", 0),
        ("kick_bass", [0.90, 0.45, 0.40, 0.30, 0.75, 0.60, 0.0, 0.0], "mono", 0),
        ("endless", [0.30, 0.30, 1.0, 0.15, 0.55, 0.05, 0.30, 0.0], "mono", 0),
    ],
}


# The drum kits: a preset sets all 24 keys, each playing its own sound with its own four controls. The values are those of
# the OP-1 Field's presets (op-1-field/bass-drums-and-sequencer), by kind of drum: the kit's tune in semitones, then decay,
# tone and snap, 0 to 100. A kit's keys are listed by kind, from the lowest key (F) up.
KITS = {
    "drums808": ("kick kick snare rim snare clap tom hat tom hat tom cymbal conga bell conga claves conga maracas kick hat tom hat clap cymbal",
                 "kick snare clap rim claves maracas tom conga bell hat cymbal", {
        "classic": (0, [50] * 11, [50] * 11, [50] * 11),
        "boom": (-3, [78, 58, 60, 54, 50, 54, 68, 60, 56, 54, 60], [44, 40, 42, 44, 46, 44, 44, 46, 44, 42, 42], [60, 54, 62, 50, 46, 50, 54, 50, 50, 46, 46]),
        "tight": (1, [30, 30, 26, 40, 40, 36, 30, 32, 32, 32, 30], [56, 60, 58, 56, 54, 56, 54, 52, 56, 58, 56], [72, 64, 40, 62, 60, 40, 66, 60, 64, 60, 58]),
        "electro": (3, [44, 42, 56, 50, 46, 44, 58, 48, 62, 40, 54], [66, 68, 64, 62, 58, 62, 72, 60, 60, 66, 64], [80, 78, 72, 70, 66, 46, 74, 64, 70, 70, 66]),
        "dusty": (-1, [42, 40, 38, 44, 44, 42, 42, 42, 40, 36, 38], [30, 28, 30, 34, 34, 28, 34, 36, 32, 26, 26], [34, 40, 36, 38, 36, 62, 34, 36, 38, 30, 30]),
    }),
    "drums909": ("kick kick snare rim snare clap tom hat tom hat tom crash kick ride snare rim snare clap kick hat tom hat ride crash",
                 "kick snare clap rim tom hat crash ride", {
        "classic": (0, [50] * 8, [50] * 8, [50] * 8),
        "warehouse": (-2, [66, 58, 66, 50, 62, 54, 60, 54], [44, 46, 48, 50, 44, 56, 54, 54], [68, 62, 64, 56, 58, 54, 52, 54]),
        "tight": (1, [32, 34, 30, 40, 32, 34, 30, 34], [56, 58, 56, 56, 54, 60, 56, 58], [72, 60, 42, 62, 62, 60, 52, 58]),
        "rave": (3, [48, 56, 60, 52, 56, 46, 56, 50], [68, 66, 64, 62, 70, 66, 64, 64], [84, 78, 74, 70, 72, 66, 64, 66]),
        "dub": (-4, [58, 44, 64, 46, 66, 42, 58, 46], [30, 32, 30, 36, 34, 30, 30, 32], [30, 42, 60, 40, 40, 34, 34, 36]),
    }),
}


def pad(model, controls):
    """A key as the OP-XY saves it: a kit of more than 16 sounds packs seven 7-bit controls, the sound's number and a mark of
    15 into four 15-bit words (the SDK's DrumStorage.hpp, drum_pack)."""
    bits = 15 << 56 | model << 49
    for i, c in enumerate(controls):
        bits |= c << 7 * i
    return {"model": "fm slap", "params": [bits >> 15 * w & 0x7FFF for w in range(4)], "playmode": "oneshot", "hikey": 53 + model}


def regions(kit, sound):
    keys, kinds, sounds = KITS[kit]
    kinds = kinds.split()
    tune, decay, tone, snap = sounds[sound]
    control = lambda percent: min(127, round(percent * 1.28))
    out = []
    for key, kind in enumerate(keys.split()):
        k = kinds.index(kind)
        out.append(pad(key, [min(127, round(64 + tune * 64 / 12)), control(decay[k]), control(tone[k]), control(snap[k]), 64, 64, 64]))
    return out


def word(value):
    if isinstance(value, tuple):                    # a choice sits in the middle of its part of the range
        _, n, of = value
        return (n * 32767 + 32767 // 2) // of
    return math.floor(value * 32767 + 0.5)


def main(sdk):
    sys.path.insert(0, sdk)
    from tooling.machines.discovery import machine_at
    from tooling.adapters.registration import default_preset
    for name, sounds in list(SOUNDS.items()) + [(kit, [(s, None, "poly", 0) for s in KITS[kit][2]]) for kit in KITS]:
        root = HERE / name
        record = json.loads((root / "machine.json").read_text())
        folder = root / "presets"
        if not folder.is_dir() or not any(folder.iterdir()):
            record.pop("presets", None)             # the SDK refuses a machine that names an empty folder
            (root / "machine.json").write_text(json.dumps(record, indent=2) + "\n")
        machine = machine_at(root)
        folder.mkdir(exist_ok=True)
        for sound, values, play, octave in sounds:
            preset = default_preset(machine)
            if values is None:
                preset["regions"] = regions(name, sound)
            else:
                preset["engine"]["params"] = [word(v) for v in values]
                preset["engine"]["playmode"] = play
                if play == "legato":                # notes that overlap slide and hard notes stand out, as acid seq plays them
                    preset["engine"]["portamento.amount"] = 6554
                    preset["engine"]["velocity.sensitivity"] = 24576
            preset["octave"] = octave
            (folder / (sound + ".json")).write_text(json.dumps(preset, indent=2) + "\n")
        if record.get("presets") != "presets":
            record["presets"] = "presets"
            (root / "machine.json").write_text(json.dumps(record, indent=2) + "\n")
        machine_at(root)                            # the SDK reads the folder: a preset it refuses stops here
        print(name, [s[0] for s in sounds])


if __name__ == "__main__":
    main(sys.argv[1])
