"""The sound table a kit hands to drumkit.h, for each kit's tools/make_panel.py."""
TONE, METAL, BELL, CLAP = "tone", "metal", "bell", "clap"
OPENS = 0x80


def sounds_h(namespace, sounds, pieces):
    """`sounds`: rows of (kind, choke, piece, f1, f2, decay ms, pitch depth, pitch ms, noise, noise ms, level, name)."""
    assert len(sounds) == 24
    rows = []
    for kind, choke, piece, f1, f2, decay, depth, ptime, noise, ndecay, level, name in sounds:
        assert len(name) <= 8, name
        step = lambda ms: min(65535, 11889 // ms) if ms else 0    # the share lost every 8 samples at 44.1 kHz, Q16
        rows.append(f'    {{drumkit::{kind}, {choke}, {pieces.index(piece)}, {f1}, {f2}, {decay}, {step(decay)}, {depth}, {step(ptime)}, '
                    f'{noise}, {step(ndecay)}, {level}, "{name}"}},')
    return (f"// The kit's 24 sounds: kind, choke, piece, f1, f2, decay ms, decay step, pitch depth, pitch step, noise, noise step, level, name.\n"
            f"const unsigned sound_count = {len(sounds)};\n"
            f"const drumkit::Sound sounds[sound_count] = {{\n" + "\n".join(rows) + "\n};\n")
