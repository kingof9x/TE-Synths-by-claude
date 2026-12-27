// Tape echo's sound checks, compiled for the host and run by python sdk.py test.
#include "../fx.cpp"
#include "fx_check.h"

using namespace fx_check;
typedef Send<tapeecho::State> Rig;

static void set(Rig& rig, u32 time, double feedback, double tone) {
    rig.parameters[0] = length(time);
    rig.parameters[1] = knob(feedback);
    rig.parameters[2] = knob(tone);
    rig.parameters[3] = full;
}
static int once(u32 n, u32) { return n < 32 ? 20000 : 0; }
static int burst(u32 n, u32) { return n < 2000 ? (n & 16 ? 16000 : -16000) : 0; }
// The loudest sample around each of the first two repeats.
static int repeat(const Rig& rig, u32 time, u32 which) { return rig.peak(time * which - 300, time * which + 2400); }

int main() {
    const u32 words = tapeecho::kBufferWords;
    {   // An eighth note at 120 is 11025 frames, give or take the tape's wander; the same on both sides.
        Rig rig(words);
        set(rig, 4, 0.5, 0.5);
        rig.run(tapeecho::process, 44100, once);
        const int at = rig.first(0, 2000);
        check("nothing before the first repeat (the buffer's old sound is never read)", rig.peak(0, 10900) == 0);
        check("the first repeat comes an eighth note later", at > 10960 && at < 11090);
        bool same = true;
        for (u32 n = 0; n < rig.left.size(); ++n) same = same && rig.left[n] == rig.right[n];
        check("the echo is in the middle", same);
        check("the output is whole 16-bit steps", rig.whole);
        check("the page is told the tempo, the time and the hit", rig.words[0] == 58800 && rig.words[2] == 11025 && rig.words[1] == 1);
    }
    {   // Every stock length at 120.
        static const u32 frames[8] = {2756, 4134, 5512, 8268, 11025, 16537, 22050, 44100};
        bool ok = true;
        for (u32 n = 0; n < 8; ++n) {
            Rig rig(words);
            set(rig, n, 0.3, 0.5);
            rig.run(tapeecho::process, 50000, once);
            const int at = rig.first(0, 1500), want = static_cast<int>(frames[n]);
            ok = ok && at > want - 70 && at < want + 70;
        }
        check("all eight lengths land on the beat at 120", ok);
    }
    {   // Each repeat is softer; dark is duller than open; the tail ends in exact silence.
        Rig open(words), dark(words), most(words);
        set(open, 4, 0.5, 0.5);
        set(dark, 4, 0.5, 0);
        set(most, 2, 1, 0.5);
        open.run(tapeecho::process, 44100, burst);
        dark.run(tapeecho::process, 44100, burst);
        most.run(tapeecho::process, 44100 * 90, burst);
        check("each repeat is softer", repeat(open, 11025, 2) < repeat(open, 11025, 1) && repeat(open, 11025, 2) > 0);
        check("dark tone dulls the repeats", repeat(dark, 11025, 1) * 2 < repeat(open, 11025, 1));
        check("the tail reaches silence at the most feedback", most.peak(44100 * 88, 44100 * 90) == 0);
        check("and the page is told the tape has stopped", (most.words[3] & 65536u) == 0);
    }
    {   // Full-scale sound with the most feedback saturates instead of running away.
        Rig rig(words);
        set(rig, 0, 1, 0.5);
        rig.run(tapeecho::process, 44100 * 4, [](u32 n, u32) { return n & 64 ? 32767 : -32767; });
        check("full scale in stays in range", rig.peak(0, 44100 * 4) <= 32767 && rig.peak(44100 * 3, 44100 * 4) > 15000);
    }
    {   // A new time is slid to, not jumped to.
        Rig rig(words);
        set(rig, 4, 0.5, 0.5);
        rig.run(tapeecho::process, 8000, once);
        const u32 before = rig.words[2];
        set(rig, 2, 0.5, 0.5);
        rig.run(tapeecho::process, 640, silence);
        const u32 during = rig.words[2];
        rig.run(tapeecho::process, 44100, silence);
        check("the time slides to a new length", before == 11025 && during < 11025 && during > 5512 && rig.words[2] == 5512);
    }
    {   // Outside a send there is no buffer: silence. An engine reset forgets the repeats.
        Rig rig(words);
        set(rig, 4, 0.9, 0.5);
        int a[opxy::block_frames], b[opxy::block_frames];
        for (u32 i = 0; i < opxy::block_frames; ++i) a[i] = b[i] = 20000;
        rig.block(tapeecho::process, a, b, false);
        check("no buffer gives silence", rig.peak(0, 64) == 0);
        rig.run(tapeecho::process, 8000, once);
        tapeecho::initialize(rig.state);
        rig.run(tapeecho::process, 30000, silence);
        check("a reset forgets the repeats", rig.peak(8064, 38064) == 0);
    }
    check("the state fits", sizeof(tapeecho::State) <= 472);
    if (!failures) std::puts("tape echo: all sound checks passed");
    return failures ? 1 : 0;
}
