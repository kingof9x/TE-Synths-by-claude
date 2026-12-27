#!/usr/bin/env python3
"""Packs the files each device needs into the zips the web page offers (docs/dl).

    python3 tools/make_downloads.py

One zip for each device and one for each instrument on each device. Run it again after a pack, a plugin file or an
OP-XY machine changes. The same files always give the same zips. Standard library only.
"""
import pathlib
import zipfile

ROOT = pathlib.Path(__file__).resolve().parents[1]
OUT = ROOT / "docs" / "dl"
REPO = "https://github.com/kingof9x/TE-Synths-by-claude"
PAGE = "https://kingof9x.github.io/TE-Synths-by-claude/"
FIELD, KITS, OG, XY = "op-1-field/synths-and-effects", "op-1-field/bass-drums-and-sequencer", "op-1", "op-xy"

# id: name, OP-1 Field pack, its licence notes, original OP-1 plugin file, its sounds folder, OP-XY machine folder
THINGS = {
    "acidrain": ("clawd acid rain", f"{FIELD}/packs/clawd acid rain.pack", f"{FIELD}/acidrain", "clawd_acid_rain", "clawd acid rain", "acidrain"),
    "macroosc": ("clawd braids", f"{FIELD}/packs/clawd braids.pack", f"{FIELD}/macroosc", "clawd_braids", "clawd braids", "macroosc"),
    "timestretch": ("clawd stretch", f"{FIELD}/packs/clawd stretch.pack", f"{FIELD}/timestretch", "clawd_stretch", "clawd stretch", "stretch"),
    "bass808": ("clawd 808 bass", f"{KITS}/bass808/clawd 808 bass.pack", f"{KITS}/bass808", "clawd_808_bass", "clawd 808 bass", "bass808"),
    "drums808": ("clawd 808 drums", f"{KITS}/drums808/clawd 808 drums.pack", f"{KITS}/drums808", "clawd_808_drums", "clawd 808 drums", "drums808"),
    "drums909": ("clawd 909 drums", f"{KITS}/drums909/clawd 909 drums.pack", f"{KITS}/drums909", "clawd_909_drums", "clawd 909 drums", "drums909"),
    "acidseq": ("clawd acid seq", f"{KITS}/seq/clawd acid seq.pack", f"{KITS}/seq", "clawd_acid_seq", None, "acidseq"),
    "syncdelay": ("clawd delay", f"{FIELD}/packs/clawd delay.pack", f"{FIELD}/syncdelay", "clawd_delay", None, "syncdelay"),
    "tapeecho": ("clawd tape echo", f"{FIELD}/packs/clawd tape echo.pack", f"{FIELD}/tapeecho", "clawd_tape_echo", None, "tapeecho"),
    "spew": ("clawd spew", f"{FIELD}/packs/clawd spew.pack", f"{FIELD}/spew", "clawd_spew", None, "spew"),
}

INSTALL = {
    "field": """For the OP-1 Field, OS 1.7.3 with open-field installed.

open-field changes how the firmware runs. It can stop the unit from starting
and void its warranty. Read https://github.com/LaP0573/open-field first, and
keep its steps for going back to the stock firmware at hand.

1. Connect the OP-1 Field and open https://lap0573.github.io/open-field/
2. Add each .pack with + and install as the page says.
3. Restart the unit.
4. Synths: shift + T1 on a synth sound. Drums: shift + T1 on a drum sound that
   uses the drum sampler. Effects: shift + T3 on a sound, or the master's
   effect on the mixer. clawd-acid-seq: the synth sequencer list.
5. Every name starts with clawd. Older packs without it (acidrain.pack and so
   on) are other packs to the unit: delete them from packs/ in disk mode.
   Sounds saved with them stay tied to the old names.
6. The drum kits' presets: hold shift and turn the blue knob on the kit's page.
   They are also drum sounds here: in disk mode, copy the folders in presets/
   into the unit's drum folder.
The effects' track sends need open-field base 71 or later, the drum kits base
65, timestretch base 39.
""",
    "og": """For the original OP-1 running the op1r custom firmware (built against op1r 84).

Installing op1r replaces the OP-1's firmware. Read
https://github.com/pcppcp/op1r#readme first. The bootloader is not touched, so
the stock firmware can be put back.

1. Connect the OP-1 by USB and open https://pcppcp.github.io/op1r/web/ in
   Chrome or Edge.
2. Press Connect OP-1. In section 3, under "Own plugin files", choose the
   .op1p files.
3. The OP-1 asks before anything changes: T1 restarts and applies, T2 cancels.
4. Synths and drums: shift + T1 on a synth slot. clawd acid seq: the sequencer list.
   Effects: a sound's effect list or the master's.
Sounds: in disk mode, copy the folders in presets/ into the OP-1's synth folder.
""",
    "xy": """Source folders for the OP-XY, not a firmware file.

Open-XY builds a custom firmware by linking machines into the stock OS 1.2.1
copied from your own OP-XY (os.ldr). That file is Teenage Engineering's and
can't be shared, so the build has to run on your computer.

1. Get the Open-XY SDK: https://github.com/etcetc000/open-xy
   Read its caveats first. Custom firmware can stop a unit from starting.
2. Follow https://github.com/etcetc000/open-xy/blob/staging/docs/build.md
   Fetch the tools, copy os.ldr from your OP-XY, add the folders from this zip
   as machines, build and install.
Each folder's README lists its controls. acidrain and macroosc keep the
original machines' IDs, so build them in place of the originals.
""",
}
DEVICE = {"field": "OP-1 Field", "og": "original OP-1", "xy": "OP-XY"}
WHOLE = {"field": "clawd-op-1-field", "og": "clawd-original-op-1", "xy": "clawd-op-xy-machines"}


def tree(folder, into):
    top = ROOT / folder
    return [(p, f"{into}/{p.relative_to(top).as_posix()}") for p in sorted(top.rglob("*"))
            if p.is_file() and "__pycache__" not in p.parts]


def legal(folder, into):
    """The licence and notice files under a folder."""
    return [(p, f"{into}/{'-'.join(p.relative_to(ROOT / folder).parts)}") for p in sorted((ROOT / folder).rglob("*"))
            if p.is_file() and p.name.split(".")[0].upper() in ("LICENSE", "NOTICE")]


def files(device, thing):
    name, pack, notes, plugin, sounds, machine = THINGS[thing]
    if device == "field":
        have = [(ROOT / pack, pathlib.Path(pack).name)] + legal(notes, f"licences/{thing}")
        return have + (tree(f"{KITS}/presets/{name}", f"presets/{name}") if thing.startswith("drums") else [])
    if device == "og":
        have = [(ROOT / OG / "dist" / f"{plugin}.op1p", f"{plugin}.op1p"),
                (ROOT / OG / "LICENSE", "LICENSE"), (ROOT / OG / "NOTICE", "NOTICE")]
        return have + (tree(f"{OG}/dist/presets/{sounds}", f"presets/{sounds}") if sounds else [])
    return tree(f"{XY}/{machine}", machine) + tree(f"{XY}/tools", "tools") + tree(f"{XY}/LICENSES", "LICENSES")


def write(name, device, things):
    title = "all ten instruments" if len(things) > 1 else THINGS[things[0]][0]
    text = f"{title}, {DEVICE[device]}\nFrom {REPO}\nPictures and notes: {PAGE}\n\n{INSTALL[device]}"
    text += "\nThe source code and the licences are in the repository above. Use at your own risk.\n"
    inside = {}
    for thing in things:
        for path, at in files(device, thing):
            inside[at] = path.read_bytes()
    inside["README.txt"] = text.encode()
    with zipfile.ZipFile(OUT / f"{name}.zip", "w") as z:
        for at in sorted(inside):
            info = zipfile.ZipInfo(at, (2026, 12, 27, 0, 0, 0))
            info.compress_type = zipfile.ZIP_DEFLATED
            info.external_attr = 0o644 << 16
            z.writestr(info, inside[at], compresslevel=9)


OUT.mkdir(parents=True, exist_ok=True)
for device in DEVICE:
    write(WHOLE[device], device, list(THINGS))
    for thing in THINGS:
        write(f"clawd-{device}-{thing}", device, [thing])
print(f"{len(list(OUT.glob('*.zip')))} zips in {OUT}")
