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
    "acidrain": [   # cutoff, reso, env mod, decay, accent (off on auto), slide (off on auto), ph, dew
        ("drizzle", [0.549, 0.275, 0.275, 0.427, pick(0, 3), pick(0, 3), 1.0, 0.0], "mono", 0),
        ("bubble", [0.153, 0.916, 0.610, 0.214, pick(1, 3), pick(0, 3), 0.793, 0.0], "mono", 0),
        ("glide", [0.336, 0.610, 0.549, 0.366, pick(0, 3), pick(1, 3), 0.855, 0.0], "mono", 0),
        ("storm", [0.275, 0.885, 0.946, 0.122, pick(2, 3), pick(2, 3), 0.092, 1.0], "mono", 0),
        ("sub_drip", [0.092, 0.244, 0.366, 0.610, pick(0, 3), pick(0, 3), 1.0, 0.0], "mono", -1),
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


def word(value):
    if isinstance(value, tuple):                    # a choice sits in the middle of its part of the range
        _, n, of = value
        return (n * 32767 + 32767 // 2) // of
    return math.floor(value * 32767 + 0.5)


def main(sdk):
    sys.path.insert(0, sdk)
    from tooling.machines.discovery import machine_at
    from tooling.adapters.registration import default_preset
    for name, sounds in SOUNDS.items():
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
            preset["engine"]["params"] = [word(v) for v in values]
            preset["engine"]["playmode"] = play
            preset["octave"] = octave
            (folder / (sound + ".json")).write_text(json.dumps(preset, indent=2) + "\n")
        if record.get("presets") != "presets":
            record["presets"] = "presets"
            (root / "machine.json").write_text(json.dumps(record, indent=2) + "\n")
        machine_at(root)                            # the SDK reads the folder: a preset it refuses stops here
        print(name, [s[0] for s in sounds])


if __name__ == "__main__":
    main(sys.argv[1])
