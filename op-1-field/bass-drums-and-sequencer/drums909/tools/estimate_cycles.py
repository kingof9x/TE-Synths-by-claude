"""A static, pessimistic estimate of one drums909_render call's cycles, from the disassembly build.py writes
(out/drums909_render.dis). It is an estimate from the compiled code, not a measurement on the unit.

Model (Blackfin, the bf707 the compiler targets):
  - every instruction 1 cycle;
  - a 32-bit multiply (`*=`) 5 cycles in all (4 extra); 16 x 16 multiplies (`(IS)`) 1;
  - every load 1 extra cycle (a stall if its result is used at once: assumed always);
  - the render's sound is made in hardware loops (LSETUP) of 32 frames, run 4 times a block: 128 frames go
    through the costliest loop (the drums are one family a voice; the worst family is taken);
  - every instruction outside the loops counted 4 times (as if all ran in each quarter block; really only one
    family's branch and the setup run), plus the extra cycles above.
It does not model cache misses or interrupts; the declaration adds headroom for those.

    python -I tools/estimate_cycles.py
"""
import os
import re

HERE = os.path.dirname(os.path.abspath(__file__))
DIS = os.path.join(HERE, "..", "out", "drums909_render.dis")


def cost(text):
    c = 1
    if "*=" in text:
        c += 4
    if re.search(r"= *[BW]?\[", text):
        c += 1
    return c


def main():
    ins = []
    for line in open(DIS):
        m = re.match(r"\s*([0-9a-f]+):\s*(.*)", line)
        if m:
            ins.append((int(m.group(1), 16), m.group(2)))
    loops = []
    for _, text in ins:
        m = re.search(r"LSETUP\(0x([0-9a-f]+) .*?, 0x([0-9a-f]+) ", text)
        if m:
            loops.append((int(m.group(1), 16), int(m.group(2), 16)))
    inside = set()
    rows = []
    for a, b in loops:
        body = [(x, t) for x, t in ins if a <= x <= b]
        inside.update(x for x, _ in body)
        rows.append((a, b, len(body), sum("*=" in t for _, t in body), sum(cost(t) for _, t in body)))
    frame_loops = [r for r in rows if r[2] > 4]                      # the 32-frame loops (not the 1-instruction clears)
    worst = max(r[4] for r in frame_loops)
    outside = sum(cost(t) for x, t in ins if x not in inside)
    total = worst * 128 + outside * 4
    print("instructions in render: %d, hardware loops: %d" % (len(ins), len(rows)))
    for a, b, n, mul, c in rows:
        print("  loop 0x%04x-0x%04x: %3d instructions, %d 32-bit multiplies, ~%d cycles an iteration" % (a, b, n, mul, c))
    print("costliest frame loop: ~%d cycles a frame -> %d for 128 frames" % (worst, worst * 128))
    print("outside the loops: ~%d cycles, counted 4 times: %d" % (outside, outside * 4))
    print("estimate for one render (one voice, one block): ~%d cycles" % total)
    print("with 50%% headroom for cache misses and interrupts, rounded up to a thousand: %d" % (-(-int(total * 1.5) // 1000) * 1000))


if __name__ == "__main__":
    main()
