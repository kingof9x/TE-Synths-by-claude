#pragma once
// A stand-in for the part of the OP-XY's firmware a note player talks to, for the tests: the
// chord records the firmware keeps for held roots, and its step, as the Open-XY SDK's player
// docs and its PlayerPlans.hpp describe them. It is a reading of those, not the device.
//   - a taken press with tones makes a record for its root (at most eight);
//   - Replace ends the record's sounding tones and stores the plan; with no tones the record goes;
//   - Add appends the pitches the record doesn't have; neither starts a root without a record;
//   - a release the player doesn't keep ends the root's tones and its record;
//   - each step: the player's step(), then up to eight updates, then every tone whose delay is 0
//     starts and every delay counts down.
#include "../player.cpp"
#include <cstdio>
#include <cstring>
#include <vector>

namespace stock {
using acidseq::State;
using opxy::player::Controls;
using opxy::player::Plan;
using opxy::player::Update;
using opxy::u32;

struct Event { u32 at; int on, pitch, velocity; };
struct Tone { int pitch, velocity, delay; bool started; };
struct Record { u32 root; std::vector<Tone> tones; };

struct Rig {
    State state;
    Controls controls;
    std::vector<Record> records;
    std::vector<Event> events;
    u32 now = 0, errors = 0, most_down = 0, updates_most = 0;
    bool down[128] = {};

    Rig() { std::memset(&state, 0, sizeof state); std::memset(&controls, 0, sizeof controls); controls.lowest_key = 53; controls.bpm_x10 = 1200; drain(); }

    void fail(const char* what) { if (errors++ < 5) std::printf("  stock: %s at step %u\n", what, now); }
    void on(const Tone& t) {
        if (t.velocity <= 1) fail("the keep-alive tone sounded");
        if (down[t.pitch]) fail("a note started twice");
        down[t.pitch] = true;
        events.push_back({now, 1, t.pitch, t.velocity});
        u32 count = 0;
        for (bool d : down) count += d;
        if (count > most_down) most_down = count;
    }
    void off(const Tone& t) {
        if (!down[t.pitch]) fail("a note ended that never started");
        down[t.pitch] = false;
        events.push_back({now, 0, t.pitch, 0});
    }
    Record* find(u32 root) { for (auto& r : records) if (r.root == root) return &r; return nullptr; }
    void end(u32 root) {
        for (size_t i = 0; i < records.size(); ++i) {
            if (records[i].root != root) continue;
            for (auto& t : records[i].tones) if (t.started) off(t);
            records.erase(records.begin() + i);
            return;
        }
    }
    void append(Record& r, const Plan& plan) {
        for (u32 i = 0; i < plan.count && r.tones.size() < 8; ++i) {
            bool exists = false;
            for (auto& t : r.tones) exists = exists || t.pitch == plan.tones[i].pitch;
            if (!exists) r.tones.push_back({plan.tones[i].pitch, plan.tones[i].velocity, plan.tones[i].delay, false});
        }
    }
    void apply(const Update& u) {
        if (u.plan.count > 8) { fail("a plan with more than eight tones"); return; }
        Record* r = find(u.root);
        if (!r) { fail("an update for a root with no record"); return; }
        const bool add = u.mode == opxy::player::UpdateMode::Add;
        if (!add) {
            for (auto& t : r->tones) if (t.started) off(t);
            r->tones.clear();
            if (!u.plan.count) { end(u.root); return; }
        }
        append(*r, u.plan);
    }
    void drain() {
        u32 n = 0;
        for (; n < 8; ++n) {
            Update u;
            std::memset(&u, 0, sizeof u);
            if (!acidseq::update(state, controls, u)) break;
            std::memset(controls.turned, 0, sizeof controls.turned);
            apply(u);
        }
        std::memset(controls.turned, 0, sizeof controls.turned);
        if (n > updates_most) updates_most = n;
    }
    void press(u32 note, opxy::player::NoteSource source = opxy::player::NoteSource::KeyboardNote, bool shift = false) {
        Plan plan;
        std::memset(&plan, 0, sizeof plan);
        controls.note_source = source;
        Controls with = controls;
        if (shift) std::memset(&with, 0xff, 4 * 11), std::memcpy(&with, &controls, 4 * 10);   // the Shift word follows value[8], lowest_key and bpm
        const bool taken = acidseq::press(state, with, note, 100, plan);
        std::memset(controls.turned, 0, sizeof controls.turned);
        controls.note_source = opxy::player::NoteSource::OtherNote;
        if (!taken) { fail("a key passed through"); return; }
        if (plan.count) {
            if (find(note)) fail("a second record for a root");
            else if (records.size() >= 8) fail("a ninth record");
            else { records.push_back({note, {}}); append(records.back(), plan); }
        }
        drain();
    }
    void release(u32 note) {
        if (!acidseq::release(state, note)) end(note);
        drain();
    }
    void steps(u32 count) {
        for (u32 i = 0; i < count; ++i) {
            if (!records.empty() || acidseq::running(state)) {
                acidseq::step(state);
                drain();
            }
            for (auto& r : records)
                for (auto& t : r.tones) {
                    if (t.delay == 0 && !t.started) { t.started = true; on(t); }
                    --t.delay;
                }
            ++now;
        }
    }
    // The firmware's stop: every record goes, then the player's reset.
    void all_notes_off() {
        while (!records.empty()) end(records.back().root);
        acidseq::reset(state);
    }
    // An encoder's click; and a turn of one of the eight values, on the page it is on.
    void click(u32 encoder) { ++controls.clicks[encoder]; drain(); }
    void to_page(u32 slot) { if (!state.edit && (slot >= 4) != (state.page != 0)) click(1); }
    void turn(u32 slot, int detents) { to_page(slot); slot &= 3; controls.turned[slot] = detents; controls.turns[slot] += detents; drain(); }
    void shift_turn(u32 slot, int detents) { to_page(slot); controls.shift_turns[slot & 3] += detents; drain(); }
    void shift_minus() { ++controls.shift_presses[opxy::player::minus_button]; drain(); }
    void shift_plus() { ++controls.shift_presses[opxy::player::plus_button]; drain(); }
    u32 sounding() const { u32 n = 0; for (bool d : down) n += d; return n; }
};
}
