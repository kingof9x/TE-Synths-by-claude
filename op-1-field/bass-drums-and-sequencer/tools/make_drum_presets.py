#!/usr/bin/env python3
"""The five presets of clawd 808 drums and clawd 909 drums as OP-1 Field drum sounds: presets/<name of the engine>/<name>.aif.

    python3 tools/make_drum_presets.py          (needs a 32-bit C++ compiler and ./work, as the tests do)

A pack can put synth sounds on the unit but not drum sounds, so these are files to copy: in disk mode, into a folder in
the unit's drum folder. Each is an ordinary OP-1 drum kit (one mono recording, 24 slices) with two members of
open-field's beside the unit's own: `op1f_engine`, which makes the sound play our engine, and `op1f_more`, the preset's
values (open-field docs/more-values.md). With the pack installed the engine makes the drums as you play; without it, or
on stock firmware, the file still plays as a kit, from the recording of the same preset.

The values and names come from each engine's PRESETS table and recipe.json: run this again after changing either.
Not loaded on an OP-1 Field yet.
"""
import json
import re
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent.parent
KITS = {"drums808": "drums808/drums808.cpp", "drums909": "drums909/src/drums909.cpp"}
RATE, SLICE = 44100, 138 * 64
POSITION = 0x7FFFFFFF / (RATE * 12)             # a slice's place: the kit's 12 seconds are 31 bits


def presets(source):
    """name -> the engine's more values in their order: the preset's number, the kit's tune, decay, tone, snap."""
    kinds = re.search(r"static const u8 GROUP\[KEYS\] = \{(.*?)\}", source, re.S)[1].replace("\n", " ").split(",")
    kinds = [k.strip() for k in kinds]
    order = [k.strip() for k in re.search(r"enum \{ (G_KICK.*?), GROUPS \}", source)[1].split(",")]
    table = re.search(r"static const panel::Preset PRESETS.*?\n\};", source, re.S)[0]
    out = {}
    for row in re.findall(r'\{"(\w+)",\s*(-?\d+),\s*\{([^}]*)\}, \{([^}]*)\}, \{([^}]*)\}\}', table):
        decay, tone, snap = ([int(v) for v in r.split(",")] for r in row[2:])
        assert len(decay) == len(tone) == len(snap) == len(order), row[0]
        by = [order.index(k) for k in kinds]
        out[row[0]] = [len(out) + 1, int(row[1])] + [decay[g] for g in by] + [tone[g] for g in by] + snap
    assert len(out) == 5
    return out


def chunk(name, body):
    return name + struct.pack(">I", len(body)) + body + (b"\0" if len(body) & 1 else b"")


def aiff(meta, samples):
    """An AIFF with the unit's own chunk before the sound, as OP-1 kits have it."""
    count = len(samples) // 2
    big = bytearray(samples)
    big[0::2], big[1::2] = samples[1::2], samples[0::2]
    rate = struct.pack(">HQ", 16383 + 15, RATE << (63 - 15))
    text = json.dumps(meta, separators=(",", ":"), sort_keys=True).encode() + b"\n"
    text += b" " * (len(text) & 1)
    body = (chunk(b"COMM", struct.pack(">hIh", 1, count, 16) + rate) + chunk(b"APPL", b"op-1" + text)
            + chunk(b"SSND", struct.pack(">II", 0, 0) + bytes(big)))
    return b"FORM" + struct.pack(">I", len(body) + 4) + b"AIFF" + body


def main():
    for kit, path in KITS.items():
        recipe = json.loads((HERE / kit / "recipe.json").read_text())
        ask = recipe["card"]["asks"][0]
        folder = HERE / "presets" / recipe["name"]
        folder.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory() as scratch:
            program = str(Path(scratch) / "wave")
            source = (HERE / path).read_text()
            card = re.search(r'extern "C" const Op1fCard (\w+)', source)[1]
            subprocess.run(["g++", "-m32", "-std=gnu++11", "-O2", "-DOP1F_HOST", "-Iwork/open-field/module", "-Icommon", f'-DKIT_SOURCE="../{path}"',
                            f"-DRENDER={kit}_render", f"-DCARD={card}", "tools/kit_wave.cpp", "-o", program], check=True, cwd=HERE)
            for name, values in presets(source).items():
                assert len(values) == len(ask["more"]) and all(m["low"] <= v <= m["high"] for v, m in zip(values, ask["more"])), name
                samples = subprocess.run([program] + [str(v) for v in values], check=True, capture_output=True).stdout
                assert len(samples) == 24 * SLICE * 2
                place = lambda frame: int(frame * POSITION)
                meta = {
                    "drum_version": 2, "type": "drum", "name": name, "octave": 0,
                    "start": [place(k * SLICE) for k in range(24)], "end": [place((k + 1) * SLICE - 1) for k in range(24)],
                    "pitch": [0] * 24, "playmode": [8192] * 24, "reverse": [8192] * 24, "volume": [8192] * 24,
                    "dyna_env": [0, 8192, 0, 8192, 0, 0, 0, 0],
                    "fx_active": False, "fx_type": "delay", "fx_params": [8000] * 8,
                    "lfo_active": False, "lfo_type": "tremolo", "lfo_params": [16000, 16000, 16000, 16000, 0, 0, 0, 0],
                    "op1f_engine": ask["name"], "op1f_more": {"engine": {"name": ask["name"], "values": values}},
                }
                (folder / f"{name}.aif").write_bytes(aiff(meta, samples))
        print(kit, list(presets(source)))


if __name__ == "__main__":
    main()
