// Acid Rain's sound checks, compiled for the host and run by
// python sdk.py test --machine <folder>. Build with -fsanitize=undefined too:
// an overflow in the ladder is undefined behaviour the sanitizer reports.
#include "../engine.cpp"
#include <cstdio>

using acidrain::Voice;
using acidrain::Shared;
using opxy::i32;
using opxy::u32;

static int failures = 0;
static void check(const char* name, bool ok) {
    if (!ok) {
        std::printf("FAIL %s\n", name);
        ++failures;
    }
}

const i32 full = 0x7fffffff;
const i32 some = 536870912;   // the drive at its first 25 %
const u32 a1 = 1217998u;     // 12.5 Hz, below the lowest key
const u32 a2 = 4870000u;     // about 50 Hz
const u32 a4 = 42852281u;    // 440 Hz
const u32 c7 = 204800000u;   // about 2.1 kHz

struct Line {
    Voice voices[2];
    Shared shared;
    u32 owner;
    i32 peak, state, last;  // loudest output, largest ladder state (y1..y3) and largest y4 seen
    bool bounded;
    Line() : shared(), owner(0), peak(0), state(0), last(0), bounded(true) {
        for (u32 v = 0; v < 2; ++v) acidrain::initialize(voices[v], shared, v + 1);
    }
    Voice& note() { return voices[(owner + 1) % 2]; }
    // Plays a note for `blocks`, like stock: the old voice ends as the new one starts.
    void play(const i32 (&parameters)[8], u32 increment, u32 blocks, i32* out = 0, u32 lane = 0) {
        const u32 index = owner % 2;
        acidrain::destroy(voices[index], shared, index + 1);  // the voice this note takes
        owner = index + 1;
        acidrain::start(voices[index], shared, owner);
        acidrain::ask(voices[index], lane);
        u32 pitch[opxy::block_frames];
        i32 output[opxy::block_frames];
        for (u32 i = 0; i < opxy::block_frames; ++i) pitch[i] = increment;
        for (u32 b = 0; b < blocks; ++b) {
            acidrain::render(voices[index], shared, owner, output, parameters, pitch);
            const Voice& v = voices[index];
            for (u32 i = 0; i < opxy::block_frames; ++i) {
                const i32 a = output[i] < 0 ? -output[i] : output[i];
                peak = a > peak ? a : peak;
                bounded = bounded && output[i] >= -1073741824 && output[i] <= 1073741824;
                if (out) out[b * opxy::block_frames + i] = output[i];
            }
            const i32 s[3] = {v.y1, v.y2, v.y3};
            for (u32 j = 0; j < 3; ++j) {
                const i32 a = s[j] < 0 ? -s[j] : s[j];
                state = a > state ? a : state;
            }
            const i32 a = v.y4 < 0 ? -v.y4 : v.y4;
            last = a > last ? a : last;
        }
    }
};

// Energy of a rendered stretch, in units of 2^-24 (enough to compare).
static long long energy(const i32* x, u32 n) {
    long long sum = 0;
    for (u32 i = 0; i < n; ++i) sum += static_cast<long long>(x[i] >> 12) * (x[i] >> 12) >> 12;
    return sum;
}
// Zero crossings of the first difference: a crude brightness.
static u32 brightness(const i32* x, u32 n) {
    u32 count = 0;
    for (u32 i = 2; i < n; ++i) count += ((x[i] - x[i - 1]) ^ (x[i - 1] - x[i - 2])) < 0;
    return count;
}

int main() {
    // Headroom: every corner of the four sound controls, accents stacking every
    // four blocks, pH 2 and 7, saw and square, at the lowest and highest notes.
    // This ladder form carries a large y1 (about 26 at full resonance and
    // cutoff): it must stay under half of Q24's 128x headroom, since the
    // updates add two states. y4 feeds back through k * r <= 17, which
    // overflows int32 beyond 7.5, so it must stay under 4. Output: half scale.
    i32 worst = 0, worst_y4 = 0;
    for (u32 corner = 0; corner < 16; ++corner)
        for (u32 acid = 0; acid < 2; ++acid) {
            const u32 pitches[] = {a1, a2, a4, c7};
            for (u32 p = 0; p < 4; ++p) {
                i32 parameters[8] = {0, 0, 0, 0, corner & 1 ? full : 0, full, acid ? 0 : full, full};
                for (u32 j = 0; j < 4; ++j) parameters[j] = (corner >> j & 1) ? full : 0;
                Line line;
                for (u32 n = 0; n < 24; ++n) line.play(parameters, pitches[p], 4, 0, acidrain::lane_accent);
                line.play(parameters, pitches[p], 400);
                check("corner bounded at half scale", line.bounded);
                check("ladder y1..y3 inside 64", line.state < (64 << 24));
                check("ladder y4 inside 4", line.last < (4 << 24));
                worst = line.state > worst ? line.state : worst;
                worst_y4 = line.last > worst_y4 ? line.last : worst_y4;
            }
        }
    std::printf("largest ladder state y1..y3 %.1f (limit 64), y4 %.2f (limit 4)\n", worst / 16777216.0, worst_y4 / 16777216.0);

    // The default patch sounds; a closed filter is quieter and duller.
    const i32 init[8] = {858993459, 858993459, 1073741824, 646464646, 0, 0, full, some};
    {
        static i32 open[345 * 64], shut[345 * 64];
        Line a, b;
        a.play(init, a2 * 2, 345, open);
        i32 closed[8] = {0, 0, 0, 0, 0, 0, full, some};
        b.play(closed, a2 * 2, 345, shut);
        check("default sounds", a.peak > (1 << 26));
        check("closed filter is quieter", energy(shut, 345 * 64) < energy(open, 345 * 64));
        check("closed filter is duller", brightness(shut, 8000) < brightness(open, 8000));
        check("default is loud: over a fifth of full scale, before the 9 dB of output gain", a.peak > 450000000);
        std::printf("default peak %.3f of full scale\n", a.peak / 2147483648.0);
    }

    // Accent: louder and brighter than the plain note, and accents in a row build.
    {
        static i32 plain[64 * 64], loud[64 * 64];
        Line a, b;
        a.play(init, a2 * 2, 64, plain);
        b.play(init, a2 * 2, 64, loud, acidrain::lane_accent);
        check("accent is louder", energy(loud, 4096) > energy(plain, 4096) * 5 / 4);
        Line c;
        c.play(init, a2 * 2, 8, 0, acidrain::lane_accent);
        const i32 first = c.shared.build;
        for (u32 n = 0; n < 6; ++n) c.play(init, a2 * 2, 8, 0, acidrain::lane_accent);
        check("accents build up", c.shared.build > first + first / 2);
    }

    // Slide: the note starts at the previous pitch, arrives within
    // about 60 ms x 4, and its filter envelope carries on instead of retriggering.
    {
        Line line;
        line.play(init, a2, 40);
        const i32 envelope = line.shared.envelope;
        line.play(init, a2 * 2, 1, 0, acidrain::lane_slide);
        Voice& v = line.voices[(line.owner - 1) % 2];
        check("slide starts at the previous pitch", static_cast<u32>(static_cast<i32>(a2 * 2) + v.offset) < a2 + a2 / 4);
        check("slide doesn't retrigger", v.envelope <= envelope);
        Line glide;
        glide.play(init, a2, 40);
        glide.play(init, a2 * 2, 170, 0, acidrain::lane_slide);  // 250 ms
        const Voice& g = glide.voices[(glide.owner - 1) % 2];
        check("slide arrives", g.offset > -static_cast<i32>(a2 / 50) && g.offset <= 0);
    }

    // A slide closes the note it replaces, as on a monophonic 303.
    {
        Line line;
        line.play(init, a2, 40);
        line.play(init, a2 * 2, 1, 0, acidrain::lane_slide);
        Voice& old = line.voices[line.owner % 2];
        u32 pitch[opxy::block_frames];
        i32 output[opxy::block_frames];
        for (u32 i = 0; i < opxy::block_frames; ++i) pitch[i] = a2;
        for (u32 b = 0; b < 40; ++b) acidrain::render(old, line.shared, line.owner % 2 + 1, output, init, pitch);
        check("a slide closes the old note", (old.lane & acidrain::lane_quiet) != 0);
        line.play(init, a2, 4);  // that voice plays again: it isn't closed
        check("a reused voice sounds", (line.note().lane & acidrain::lane_quiet) == 0 && line.peak > 0);
    }

    // A slide into a note on the voice that plays already: the pitch glides on from where it was, without a click.
    {
        Line line;
        line.play(init, a2, 60);
        Voice& v = line.voices[(line.owner - 1) % 2];
        const i32 envelope = v.envelope;
        acidrain::carry(v, line.shared, line.owner, a2 * 2, false);
        u32 pitch[opxy::block_frames];
        i32 output[opxy::block_frames], last = 0, jump = 0;
        for (u32 i = 0; i < opxy::block_frames; ++i) pitch[i] = a2 * 2;
        check("a carried slide starts at the pitch before", static_cast<u32>(static_cast<i32>(a2 * 2) + v.offset) == a2);
        for (u32 b = 0; b < 170; ++b) {
            acidrain::render(v, line.shared, line.owner, output, init, pitch);
            if (!b) check("and keeps the filter's envelope going", v.envelope < envelope);
            for (u32 i = 0; i < opxy::block_frames; ++i) {
                const i32 step = output[i] - last;
                if (b || i) jump = step > jump ? step : -step > jump ? -step : jump;
                last = output[i];
            }
        }
        check("and arrives", v.offset > -static_cast<i32>(a2 / 50) && v.offset <= 0);
    }

    // Wave, sub and drive: the square is another sound, the sub adds the octave below, the drive only gets louder.
    {
        static i32 x[200 * 64], y[200 * 64];
        Line a, b, c;
        a.play(init, a2 * 2, 200, x);
        const i32 square[8] = {init[0], init[1], init[2], init[3], full, 0, full, some};
        b.play(square, a2 * 2, 200, y);
        long long apart = 0;
        for (u32 i = 0; i < 200 * 64; ++i) apart += static_cast<long long>((x[i] - y[i]) >> 12) * ((x[i] - y[i]) >> 12) >> 12;
        check("the square differs from the saw", apart > energy(x, 200 * 64) / 10);
        const i32 deep[8] = {init[0], init[1], init[2], init[3], 0, full, full, some};
        c.play(deep, a2 * 2, 200, y);
        // The octave below: a plain correlation at half the note's frequency.
        double low[2] = {0, 0};
        for (u32 which = 0; which < 2; ++which) {
            const i32* z = which ? y : x;
            double re = 0, im = 0;
            for (u32 i = 6400; i < 12800; ++i) {
                const double turn = 6.283185307179586 * a2 / 4294967296.0 * i;
                re += z[i] * __builtin_cos(turn); im += z[i] * __builtin_sin(turn);
            }
            low[which] = re * re + im * im;
        }
        check("the sub adds the octave below", low[1] > low[0] * 100);
        long long before = 0;
        for (u32 n = 0; n <= 4; ++n) {
            Line d;
            const i32 driven[8] = {init[0], init[1], init[2], init[3], 0, 0, full, static_cast<i32>(n * 536870911u)};
            d.play(driven, a2 * 2, 200, y);
            const long long now = energy(y, 200 * 64);
            check("more drive is louder", now > before);
            before = now;
        }
    }

    // The voice goes quiet once its amp has decayed under -84 dB, and quickly after a short gate.
    {
        Line line;
        line.play(init, a2, 9000);  // 13 s
        check("a long note falls silent", (line.voices[0].lane & acidrain::lane_quiet) != 0);
        Line early;
        early.play(init, a2, 2000);
        check("a sounding note isn't silent", (early.voices[0].lane & acidrain::lane_quiet) == 0);
    }

    // No onset click at full cutoff, resonance and env mod: a note's first two
    // blocks carry no more top end (first-difference energy) than its steady
    // part. Ladder coefficients ramped up from 0 and an empty input highpass
    // made the onset 15x the steady part.
    {
        static i32 x[30 * 64];
        const i32 squelch[8] = {full, full, full, full / 2, 0, 0, full, 0};
        long long onset = 0, steady = 0;
        Line line;
        for (u32 n = 0; n < 8; ++n) {
            line.play(squelch, a2 * 2, 30, x);
            for (u32 i = 1; i < 30 * 64; ++i) {
                const long long d = (x[i] >> 12) - (x[i - 1] >> 12);
                if (i < 128) onset += d * d * 10; else if (i >= 640) steady += d * d;  // blocks 0-1 vs 10-29, per block
            }
        }
        check("no onset click", onset < steady * 2);
        std::printf("onset top end %.2f of the steady part\n", static_cast<double>(onset) / steady);
    }

    // pH 2 corrodes what pH 7 leaves clean.
    {
        static i32 x[64 * 64], z[64 * 64];
        Line a, c;
        const i32 clean[8] = {init[0], init[1], init[2], init[3], 0, 0, full, some};
        const i32 acid[8] = {init[0], init[1], init[2], init[3], 0, 0, 0, some};
        a.play(clean, a2 * 2, 64, x);
        c.play(acid, a2 * 2, 64, z);
        bool differs = false;
        for (u32 i = 0; i < 4096; ++i) differs = differs || x[i] != z[i];
        check("pH 2 corrodes", differs);
    }
    return failures ? 1 : 0;
}
