// The Clawd page's checks: every frame valid, the redraw small while a line plays, nothing
// moving at rest. With an argument it prints a short film's frames instead (tools/picture.py).
#include "stock.h"
#include "../display.cpp"

using namespace acidseq;
using Page = acidseq::Frame;
using opxy::draw::Input;

static int failures = 0;
static void check(const char* name, bool ok) {
    if (!ok) { std::printf("FAIL %s\n", name); ++failures; }
}

static DisplayState state;
static Page frame, last;

static void draw(stock::Rig& rig, u32 line, i32 elapsed, bool reduced = false) {
    Input input = {};
    input.elapsed = elapsed;
    input.track = 1;
    input.line = line;
    input.reduced_motion = reduced;
    last = frame;
    display(state, rig.state, rig.controls, opxy::PlayerScreenInput(input, false, {}, {}, {}), frame);
}
static u32 changed() {
    u32 count = 0;
    for (u32 i = 0; i < Page::node_count; ++i) count += std::memcmp(&frame.nodes[i], &last.nodes[i], sizeof frame.nodes[i]) != 0;
    return count;
}
static void print() {
    std::printf("{\"nodes\":[");
    for (u32 i = 0; i < Page::node_count; ++i) {
        const auto& node = frame.nodes[i];
        std::printf("%s[%d,%d,%d,%d,%d,%u,%u]", i ? "," : "", node.x, node.y, node.scale, node.cos, node.sin, node.shade, static_cast<unsigned>(node.paint));
    }
    std::printf("],\"texts\":[");
    for (u32 i = 0; i < Page::text_count; ++i) std::printf("%s\"%s\"", i ? "," : "", frame.texts[i].chars);
    std::printf("]}\n");
}

// A film at 15 frames a second, 120 bpm: a key, another key, then the edit view.
static int film() {
    stock::Rig rig;
    std::memset(&frame, 0, sizeof frame);
    display_reset(state);
    for (u32 f = 0; f < 220; ++f) {
        if (f == 4) rig.press(53, opxy::player::NoteSource::KeyboardNote, true);
        if (f > 4 && f < 29) rig.turn(p_type, 1), rig.turn(p_steps, 2);
        if (f == 50) rig.press(53);
        if (f == 130) rig.press(57);
        if (f == 170) { rig.release(57); rig.release(53); rig.shift_plus(); }
        if (f > 175 && f < 210 && f % 6 == 0) rig.turn(0, 1);
        if (f == 190 || f == 196) rig.turn(1, 2);
        if (f == 202) rig.turn(2, 4);
        rig.steps(32);
        draw(rig, 0, 68);
        print();
    }
    return 0;
}

int main(int argc, char**) {
    if (argc > 1) return film();
    check("DisplayState is the 56 bytes the definition declares", sizeof(DisplayState) == 56);
    const u32 key0 = 53;
    for (u32 round = 0; round < 5; ++round) {
        // Rounds: 1/16 at 120 bpm; 1/32; the edit view with every step a slide; reduced motion; 64 steps at 1/32.
        stock::Rig rig;
        std::memset(&frame, 0, sizeof frame);
        display_reset(state);
        if (round == 1) rig.turn(p_rate, 2);
        if (round == 2) { rig.turn(p_slide, 10); rig.shift_plus(); }
        if (round == 4) { rig.press(key0 + round, opxy::player::NoteSource::KeyboardNote, true); rig.turn(p_steps, 60); rig.turn(p_rate, 2); }
        rig.press(key0 + round);
        bool valid = true;
        u32 total = 0, peak = 0, frames = 0, rest = 0;
        for (u32 f = 0; f < 480; ++f) {
            if (f == 240) rig.release(key0 + round);
            if (f == 100) rig.press(key0 + 9), rig.release(key0 + 9);
            rig.steps(16);                                    // 30 frames a second at 120 bpm
            draw(rig, f / 60 & 1, 34, round == 3);
            valid = valid && opxy::draw::valid(frame);
            if (f == 0) continue;
            const u32 count = changed();
            if (f < 240) { total += count; ++frames; if (count > peak) peak = count; }
            else if (f >= 450) rest += count;
        }
        std::printf("acid seq page, round %u: %.1f nodes a frame while playing, peak %u, %u in the last second of rest\n",
                    round, static_cast<double>(total) / frames, peak, rest);
        check("every frame valid", valid);
        check("about 20 nodes a frame or fewer", total <= 22 * frames);
        check("still at rest", rest == 0);
        check("the header names what the encoders do", frame.texts[0].chars[0] != 0 && frame.texts[4].chars[0] != 0);
    }
    {   // A 20-step line goes past Clawd a step at a time, over the loop's end too, and the map shows all of it.
        stock::Rig rig;
        std::memset(&frame, 0, sizeof frame);
        display_reset(state);
        draw(rig, 0, 34);
        check("the type's name beside its number, and density in per cent", !std::strcmp(frame.texts[4].chars, "10 acid") && !std::strcmp(frame.texts[5].chars, "70%"));
        rig.press(key0, opxy::player::NoteSource::KeyboardNote, true);
        rig.turn(p_steps, 4);
        rig.turn(p_density, 15);
        draw(rig, 0, 34);
        u32 dashes = 0;
        for (u32 i = 0; i < steps_most; ++i) dashes += frame.nodes[screen::map + i].x < 480 * 1024;
        check("the map has a dash for each of the 20 steps", dashes == 20);
        rig.press(key0);
        rig.steps(30);
        draw(rig, 0, 200);
        bool follows = true, slides = true;
        for (u32 step = 0; step < 50; ++step) {
            const i32 before = state.base;
            rig.steps(60);
            draw(rig, 0, 16);
            follows = follows && state.base == rig.state.pos && state.stand == state.base && state.base == (before + 1) % 20;
            slides = slides && state.from_slip == screen::pitch;
            draw(rig, 0, 200);
            follows = follows && state.slip == 0 && opxy::draw::valid(frame);
        }
        check("the step playing comes to Clawd's place, one step at a time", follows && slides);
        u32 total = 0;
        for (u32 f = 0; f < 300; ++f) { rig.steps(16); draw(rig, 0, 34); total += changed(); }
        std::printf("acid seq page, every step a note, always moving: %.1f nodes a frame\n", total / 300.0);
        check("about 20 nodes a frame while the picture keeps moving", total <= 22 * 300);
        rig.shift_turn(7, 3);                                 // rand
        bool sight = true;
        u32 leaps = 0, cuts = 0;
        for (u32 step = 0; step < 200; ++step) {
            const i32 before = state.base;
            rig.steps(60);
            draw(rig, 1, 16);
            draw(rig, 1, 200);
            sight = sight && state.stand == rig.state.pos && in_sight(around(state.stand, state.base, 20));
            ++(state.base == before ? leaps : cuts);
        }
        check("in rand Clawd leaps about the steps in sight", get(rig.state, p_dir) == dir_random && sight && leaps > cuts && cuts > 0);
    }
    if (!failures) std::puts("acid seq: all page checks passed");
    return failures ? 1 : 0;
}
