// Spew's sound checks, compiled for the host and run by python sdk.py test.
#include "../fx.cpp"
#include "fx_check.h"

using namespace fx_check;
typedef Send<spew::State> Rig;

static void set(Rig& rig, double chaos, double feedback, u32 rate) {
    rig.parameters[0] = knob(chaos);
    rig.parameters[1] = knob(feedback);
    rig.parameters[2] = choice(rate, FXC_RATES);
    rig.parameters[3] = full;
}
static int tone(u32 n, u32) { return (n % 100 < 50 ? 12000 : -12000); }
static int loud(u32 n, u32) { return n & 64 ? 32767 : -32767; }

// Runs `seconds` of `source` and returns how many steps the effect made.
template <class Source> static u32 steps(Rig& rig, u32 seconds, Source source) {
    const u32 before = rig.words[1];
    rig.run(spew::process, 44100 * seconds, source);
    return rig.words[1] - before;
}

int main() {
    const u32 words = spew::kBufferWords;
    {   // Stopped, it counts steps itself at the tempo: sixteenths at 120 are 8 a second.
        bool ok = true;
        for (u32 rate = 0; rate < FXC_RATES; ++rate) {
            Rig rig(words);
            set(rig, 0.5, 0.55, rate);
            const u32 made = steps(rig, 8, tone), want = 16 * 96 / fxc_rate_ticks[rate];
            ok = ok && made >= want && made <= want + 2 + want / 200;
        }
        check("all fifteen rates in time at 120", ok);
        Rig slow(words, 600);
        set(slow, 0.5, 0.55, FXC_RATE_SIXTEENTH);
        const u32 made = steps(slow, 8, tone);
        check("and at 60", made >= 32 && made <= 34);
    }
    {   // Playing, the jumps fall on the sequencer's steps, however its clock moves.
        Rig rig(words);
        set(rig, 0.5, 0.55, FXC_RATE_SIXTEENTH);
        rig.transport.playing = true;
        u32 made = 0, last = 0;
        for (u32 block = 0; block < 2756; ++block) {         // four seconds, eight beats
            rig.transport.ticks96 = block * 64 * 96 / 22050;
            int a[opxy::block_frames], b[opxy::block_frames];
            for (u32 i = 0; i < opxy::block_frames; ++i) a[i] = b[i] = tone(block * 64 + i, 0);
            rig.block(spew::process, a, b);
            if (rig.words[1] != last) { last = rig.words[1]; ++made; }
        }
        check("32 sixteenth steps in eight beats of the sequencer", made == 32);
    }
    {   // Rings and stutters both come up; the stutters are exactly a 32nd or a 16th.
        Rig rig(words);
        set(rig, 0.5, 0.55, FXC_RATE_SIXTEENTH);
        u32 rings = 0, stutters = 0, off = 0, last = 0;
        for (u32 block = 0; block < 13800; ++block) {
            int a[opxy::block_frames], b[opxy::block_frames];
            for (u32 i = 0; i < opxy::block_frames; ++i) a[i] = b[i] = tone(block * 64 + i, 0);
            rig.block(spew::process, a, b);
            if (rig.words[1] == last) continue;
            last = rig.words[1];
            const u32 time = rig.words[2];
            if (time < 1000) ++rings;
            else if (time == 2756 || time == 5512) ++stutters;
            else ++off;
        }
        check("rings and stutters both come up", rings > 20 && stutters > 20);
        check("every stutter is exactly a 32nd or a 16th", off == 0);
    }
    {   // The gate: open while sound comes in, closed when it stops, and the tail ends in silence.
        Rig rig(words);
        set(rig, 1, 1, FXC_RATE_SIXTEENTH);
        rig.run(spew::process, 44100 * 2, tone);
        check("it sounds while sound comes in", rig.peak(22050, 88200) > 3000);
        check("the page is told the gate is open", rig.words[3] == 32767);
        rig.run(spew::process, 44100 * 6, silence);
        check("the gate closes when the sound stops", rig.words[3] == 0);
        check("and the tail reaches silence", rig.peak(44100 * 6, 44100 * 8) == 0);
        check("the output is whole 16-bit steps", rig.whole);
    }
    {   // Full scale with the most feedback, held for 20 s: no runaway.
        Rig rig(words);
        set(rig, 1, 1, FXC_RATES - 1);
        rig.run(spew::process, 44100 * 20, loud);
        check("full scale in stays in range", rig.peak(0, 44100 * 20) <= 32767 && rig.peak(44100 * 19, 44100 * 20) > 8000);
    }
    {   // Outside a send there is no buffer: silence. Nothing in the buffer's old sound is read.
        Rig rig(words);
        set(rig, 0.5, 0.9, FXC_RATE_SIXTEENTH);
        int a[opxy::block_frames], b[opxy::block_frames];
        for (u32 i = 0; i < opxy::block_frames; ++i) a[i] = b[i] = 20000;
        rig.block(spew::process, a, b, false);
        check("no buffer gives silence", rig.peak(0, 64) == 0);
        Rig quiet(words);
        set(quiet, 0.5, 0.9, FXC_RATE_SIXTEENTH);
        quiet.run(spew::process, 44100, silence);
        check("silence in, silence out (the buffer's old sound is never read)", quiet.peak(0, 44100) == 0);
    }
    check("the state fits", sizeof(spew::State) <= 472);
    if (!failures) std::puts("spew: all sound checks passed");
    return failures ? 1 : 0;
}
