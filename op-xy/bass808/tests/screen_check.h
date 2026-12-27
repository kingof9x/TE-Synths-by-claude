#pragma once
// Shared by the Clawd screens' host tests (a copy of op-xy/tools/screen_check.h in
// each machine's tests folder): plays a pattern through a screen and checks that
// every frame is valid, that the redraw stays small (the OP-XY redraws only the
// nodes that changed, and that redraw is the cost) and that nothing moves at rest.
#include <opxy/ui/ScreenInput.hpp>
#include <opxy/ui/Drawing.hpp>
#include <cstdio>
#include <cstring>

namespace screen_check {
using opxy::i32;
using opxy::u32;

static int failures = 0;
static inline void check(const char* name, bool ok) {
    if (!ok) {
        std::printf("FAIL %s\n", name);
        ++failures;
    }
}

struct Result { double average; u32 peak, at_rest; bool valid; };

// Plays `rate` notes a second for 8 s at 30 frames a second, then rests for 8 s.
// `draw(input, started, frame)` runs the screen; `note(input, n)` may change the
// input as note n starts (a drum kit's played key, say).
template <class Frame, class Draw, class Note>
static Result play(const char* name, opxy::draw::Input input, Frame& frame, Draw draw, Note note, double rate = 8) {
    static Frame last;
    std::memset(&frame, 0, sizeof frame);
    input.track = 1;
    input.elapsed = 34;   // 30 frames a second, Q10
    Result result = {0, 0, 0, true};
    u32 changed = 0, frames = 0, notes = 0;
    const u32 playing = 30 * 8, total = playing + 30 * 8;
    double clock = 0, next = 0;
    for (u32 n = 0; n < total; ++n) {
        bool started = false;
        if (n < playing) {
            clock += 1.0 / 30;
            while (clock >= next) {
                ++input.note_serial;
                input.held_notes = 1;
                note(input, notes++);
                started = n > 0;
                next += 1 / rate;
            }
            if (clock - (next - 1 / rate) > 0.7 / rate && input.held_notes) { input.held_notes = 0; ++input.note_off_serial; }
        } else {
            input.held_notes = 0;
        }
        std::memcpy(&last, &frame, sizeof frame);
        draw(input, started, frame);
        if (!opxy::draw::valid(frame)) {
            std::printf("FAIL %s: invalid frame %u\n", name, n);
            for (u32 i = 0; i < Frame::node_count; ++i) {
                const auto& node = frame.nodes[i];
                if (!opxy::draw::placement(node.x, node.y, node.scale) || !opxy::draw::rotation_valid(node.cos, node.sin) ||
                    node.shade >= Frame::palette_count)
                    std::printf("  node %u: %d, %d scale %d turn %d, %d shade %u\n", i, node.x, node.y, node.scale, node.cos, node.sin, node.shade);
            }
            ++failures;
            result.valid = false;
            return result;
        }
        if (n == 0) continue;
        u32 count = 0;
        for (u32 i = 0; i < Frame::node_count; ++i) count += std::memcmp(&frame.nodes[i], &last.nodes[i], sizeof frame.nodes[i]) != 0;
        for (u32 p = 0; p < Frame::path_count; ++p) count += frame.paths[p].key != last.paths[p].key;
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
    return result;
}

// The usual verdict: about 20 changed nodes a frame or fewer, and still at rest.
static inline void judge(const char* name, const Result& result, double limit = 22) {
    char text[96];
    std::snprintf(text, sizeof text, "%s: about 20 nodes a frame or fewer", name);
    check(text, result.valid && result.average <= limit);
    std::snprintf(text, sizeof text, "%s: still at rest", name);
    check(text, result.valid && result.at_rest == 0);
}

// The eight controls as a synth's input: every slot, and the first four on the encoders.
static inline opxy::draw::Input synth_input(const i32 (&slots)[8], bool reduced = false) {
    opxy::draw::Input input = {};
    for (u32 i = 0; i < 8; ++i) input.slots[i] = slots[i];
    for (u32 i = 0; i < 4; ++i) { input.parameters[i] = slots[i]; input.shown[i] = static_cast<opxy::u8>(i); }
    input.reduced_motion = reduced;
    return input;
}
}
