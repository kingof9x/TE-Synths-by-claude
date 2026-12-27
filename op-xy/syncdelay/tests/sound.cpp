// Sync delay's sound checks, compiled for the host and run by python sdk.py test.
#include "../fx.cpp"
#include "fx_check.h"

using namespace fx_check;
typedef Send<syncdelay::State> Rig;

static void set(Rig& rig, u32 time, double feedback, double spread) {
    rig.parameters[0] = length(time);
    rig.parameters[1] = knob(feedback);
    rig.parameters[2] = knob(spread);
    rig.parameters[3] = full;
}
static int once(u32 n, u32) { return n < 32 ? 20000 : 0; }

int main() {
    const u32 words = syncdelay::kBufferWords;
    {   // An eighth note at 120 is 11025 frames: left, then right, each softer by the feedback.
        Rig rig(words);
        set(rig, 4, 0.5, 1);
        rig.run(syncdelay::process, 44100, once);
        check("nothing before the first repeat (the buffer's old sound is never read)", rig.peak(0, 11025) == 0);
        check("the first repeat comes an eighth note later, on the left", rig.left[11025] == 20000 && rig.right[11025] == 0);
        check("the second comes on the right, softer by the feedback", rig.right[22050] > 9450 && rig.right[22050] < 9550 && rig.left[22050] == 0);
        check("the output is whole 16-bit steps", rig.whole);
        check("the page is told the tempo, the time and the hit", rig.words[0] == 58800 && rig.words[2] == 11025 && rig.words[1] == 1);
    }
    {   // Every stock length at 120, and the same lengths at another tempo.
        static const u32 frames[8] = {2756, 4134, 5512, 8268, 11025, 16537, 22050, 44100};
        bool ok = true, slow = true;
        for (u32 n = 0; n < 8; ++n) {
            Rig rig(words), other(words, 900);
            set(rig, n, 0.3, 1);
            set(other, n, 0.3, 1);
            rig.run(syncdelay::process, 50000, once);
            other.run(syncdelay::process, 70000, once);
            const int at = rig.first(64, 5000), late = other.first(64, 5000);
            ok = ok && at >= static_cast<int>(frames[n]) - 1 && at <= static_cast<int>(frames[n]) + 1;
            const int want = static_cast<int>(frames[n] * 4 / 3);
            slow = slow && late >= want - 2 && late <= want + 2;
        }
        check("all eight lengths land on the beat at 120", ok);
        check("and at 90", slow);
    }
    {   // Spread at 0: every repeat in the middle.
        Rig rig(words);
        set(rig, 2, 0.5, 0);
        rig.run(syncdelay::process, 20000, once);
        bool same = true;
        for (u32 n = 0; n < rig.left.size(); ++n) same = same && (rig.left[n] - rig.right[n] <= 2 && rig.right[n] - rig.left[n] <= 2);
        check("spread 0 puts the repeats in the middle", same && rig.peak(5000, 6000) > 4000);
    }
    {   // The tail ends in exact silence, even at the most feedback.
        Rig rig(words);
        set(rig, 2, 1, 1);
        rig.run(syncdelay::process, 44100 * 40, once);
        check("the tail reaches silence", rig.peak(44100 * 38, 44100 * 40) == 0);
    }
    {   // Full-scale sound with the most feedback stays in range and comes back.
        Rig rig(words);
        set(rig, 0, 1, 1);
        rig.run(syncdelay::process, 44100 * 2, [](u32 n, u32) { return n & 64 ? 32767 : -32767; });
        check("full scale in stays in range", rig.peak(0, 88200) <= 32767 && rig.peak(44100, 88200) > 20000);
    }
    {   // No tempo given: 120. A tempo too slow for the line: the length is halved, still in time.
        Rig none(words, 0), slow(words, 300);
        set(none, 4, 0.3, 1);
        set(slow, 7, 0.3, 1);
        none.run(syncdelay::process, 20000, once);
        slow.run(syncdelay::process, 100000, once);
        check("no tempo plays at 120", none.first(64, 5000) == 11025);
        check("a half note at 30 is halved to fit", slow.first(64, 5000) == 88200);
    }
    {   // Outside a send there is no buffer: silence. An engine reset forgets the repeats.
        Rig rig(words);
        set(rig, 4, 0.9, 1);
        int a[opxy::block_frames], b[opxy::block_frames];
        for (u32 i = 0; i < opxy::block_frames; ++i) a[i] = b[i] = 20000;
        rig.block(syncdelay::process, a, b, false);
        check("no buffer gives silence", rig.peak(0, 64) == 0);
        rig.run(syncdelay::process, 8000, once);
        syncdelay::initialize(rig.state);
        rig.run(syncdelay::process, 30000, silence);
        check("a reset forgets the repeats", rig.peak(8064, 38064) == 0);
    }
    check("the state fits", sizeof(syncdelay::State) <= 472);
    if (!failures) std::puts("sync delay: all sound checks passed");
    return failures ? 1 : 0;
}
