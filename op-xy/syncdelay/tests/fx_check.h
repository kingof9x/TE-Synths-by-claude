#pragma once
// Shared by the tempo effects' host tests (a copy of op-xy/tools/fx_check.h in each
// machine's tests folder): a send to run the effect on, and a film of its page.
#include <opxy/effect/Effect.hpp>
#include <opxy/ui/AudioSnapshot.hpp>
#include <opxy/ui/MachineScreen.hpp>
#include <opxy/ui/Drawing.hpp>
#include <cstdio>
#include <cstring>
#include <vector>

namespace fx_check {
using opxy::i32;
using opxy::u32;

static int failures = 0;
static inline void check(const char* name, bool ok) {
    if (!ok) { std::printf("FAIL %s\n", name); ++failures; }
}

const u32 snapshot_words = 5;           // what an effect may tell its page: sync delay and tape echo use four, spew five
const i32 full = 0x7fffffff;
// The stock note-length control set to its n-th length (0 .. 7).
static inline i32 length(u32 n) { return static_cast<i32>((n << 28) + (1u << 27)); }
// An enum control set to its n-th choice of `count`.
static inline i32 choice(u32 n, u32 count) { const u32 width = 0x7fffffffu / count; return static_cast<i32>(n * width + width / 2); }
// A knob from 0 to 1.
static inline i32 knob(double x) { return static_cast<i32>(x * 2147483647.0); }

// A send: the effect's state, its buffer (full of old sound, as the device's may be),
// the tempo, twelve control words and the words it publishes for its page.
template <class State> struct Send {
    State state;
    std::vector<i32> memory;
    opxy::Transport transport;
    i32 parameters[12];
    volatile u32 words[snapshot_words];
    std::vector<int> left, right;       // what came back, 16-bit
    bool whole;                         // every output word was a whole 16-bit step

    explicit Send(u32 buffer_words, u32 bpm_x10 = 1200) : memory(buffer_words, 0x7fff7fff), whole(true) {
        std::memset(&state, 0, sizeof state);
        std::memset(parameters, 0, sizeof parameters);
        for (u32 i = 0; i < snapshot_words; ++i) words[i] = 0;
        transport.bpm_x10 = bpm_x10;
        transport.ticks96 = 0;
        transport.playing = false;
    }
    // One block of 16-bit input through `process`.
    template <class Process> void block(Process process, const int* a, const int* b, bool with_buffer = true) {
        i32 l[opxy::block_frames], r[opxy::block_frames];
        for (u32 i = 0; i < opxy::block_frames; ++i) { l[i] = a[i] * 65536; r[i] = b[i] * 65536; }
        const opxy::Buffer buffer = {with_buffer ? memory.data() : nullptr, with_buffer ? static_cast<u32>(memory.size()) : 0};
        const opxy::AudioContext audio(14, words, snapshot_words);
        process(state, buffer, transport, l, r, parameters, audio);
        for (u32 i = 0; i < opxy::block_frames; ++i) {
            whole = whole && (l[i] & 0xffff) == 0 && (r[i] & 0xffff) == 0;
            left.push_back(l[i] / 65536);
            right.push_back(r[i] / 65536);
        }
    }
    // `frames` of sound (rounded up to whole blocks): source(n, side) gives the input, 16-bit.
    template <class Process, class Source> void run(Process process, u32 frames, Source source) {
        for (u32 n = 0; n < frames; n += opxy::block_frames) {
            int a[opxy::block_frames], b[opxy::block_frames];
            const u32 at = static_cast<u32>(left.size());
            for (u32 i = 0; i < opxy::block_frames; ++i) { a[i] = source(at + i, 0); b[i] = source(at + i, 1); }
            block(process, a, b);
        }
    }
    int peak(u32 from, u32 to) const {
        int best = 0;
        for (u32 n = from; n < to && n < left.size(); ++n) {
            const int x = left[n] < 0 ? -left[n] : left[n], y = right[n] < 0 ? -right[n] : right[n];
            best = x > best ? x : best;
            best = y > best ? y : best;
        }
        return best;
    }
    // The first frame at or after `from` where either side is `level` or louder, or -1.
    int first(u32 from, int level) const {
        for (u32 n = from; n < left.size(); ++n)
            if (left[n] >= level || left[n] <= -level || right[n] >= level || right[n] <= -level) return static_cast<int>(n);
        return -1;
    }
};

static inline int click(u32 n, u32 every, int level = 20000) { return n % every < 32 ? level : 0; }
static inline int silence(u32, u32) { return 0; }

struct Film { double average; u32 peak, at_rest; bool valid; };

// Films a page at 30 frames a second while the effect plays `source` for `seconds`,
// then through `rest` seconds of silence: every frame valid, how many nodes change
// a frame while it plays, and how many in the last second of the rest.
template <class State, class Process, class Source, class Frame, class Draw>
static Film film(const char* name, Send<State>& send, Process process, Source source, Frame& frame, Draw draw,
                 bool reduced = false, u32 seconds = 8, u32 rest = 40) {
    static Frame last;
    std::memset(&frame, 0, sizeof frame);
    opxy::draw::Input input = {};
    for (u32 i = 0; i < 8; ++i) input.slots[i] = send.parameters[i];
    for (u32 i = 0; i < 4; ++i) { input.parameters[i] = send.parameters[i]; input.shown[i] = static_cast<opxy::u8>(i); }
    input.reduced_motion = reduced;
    input.track = 14;
    input.elapsed = 34;                 // 30 frames a second, Q10
    Film result = {0, 0, 0, true};
    u32 changed = 0, frames = 0;
    const u32 playing = 30 * seconds, total = playing + 30 * rest;
    for (u32 n = 0; n < total; ++n) {
        if (n < playing) send.run(process, 1470, source);
        else send.run(process, 1470, silence);
        u32 words[snapshot_words];
        for (u32 i = 0; i < snapshot_words; ++i) words[i] = send.words[i];
        opxy::ScreenAudio audio = {};
        audio.words = {words, snapshot_words};
        std::memcpy(&last, &frame, sizeof frame);
        draw(opxy::EffectScreenInput(input, false, audio, {}, {}), frame);
        if (!opxy::draw::valid(frame)) {
            std::printf("FAIL %s: invalid frame %u\n", name, n);
            ++failures;
            result.valid = false;
            return result;
        }
        if (n == 0) continue;
        u32 count = 0;
        for (u32 i = 0; i < Frame::node_count; ++i) count += std::memcmp(&frame.nodes[i], &last.nodes[i], sizeof frame.nodes[i]) != 0;
        if (n < playing) {
            changed += count;
            ++frames;
            result.peak = count > result.peak ? count : result.peak;
        } else if (n >= total - 30) {
            result.at_rest += count;
        }
    }
    result.average = frames ? static_cast<double>(changed) / frames : 0;
    std::printf("%s: %.1f nodes a frame while playing, peak %u, %u in the last second of rest\n", name, result.average, result.peak, result.at_rest);
    char text[96];
    std::snprintf(text, sizeof text, "%s: about 20 nodes a frame or fewer", name);
    check(text, result.valid && result.average <= 22);
    std::snprintf(text, sizeof text, "%s: still at rest", name);
    check(text, result.valid && result.at_rest == 0);
    return result;
}
}
