// Acid seq's checks on a computer: the line it plays through a stand-in for the firmware's note
// player (stock.h). Run by python sdk.py test.
#include "stock.h"

using namespace acidseq;
using stock::Rig;
using stock::Event;

static int failures = 0;
static void check(const char* name, bool ok) {
    if (!ok) { std::printf("FAIL %s\n", name); ++failures; }
}

// The note of a step of the first key at the first values (root C2, minor).
static int note_of(const Step& s, int root = 36, u32 scale = 0) { return root + height(s, scale); }

int main() {
    const u32 key0 = 53;                 // the lowest key at the home octave: pattern 0
    {   // One pass of the first key's pattern, a 16th a step: every note where the pattern says.
        Rig rig;
        Pattern p;
        build(p, rig.state.keys[0], 50, 50);
        rig.press(key0);
        rig.steps(16 * 60);
        bool times = true, pitches = true, accents = true;
        u32 expected = 0, found = 0, slides = 0, overlaps = 0;
        std::vector<Event> ons;
        for (auto& e : rig.events) if (e.on && e.at < 16 * 60) ons.push_back(e);
        for (u32 i = 0; i < 16; ++i) {
            const Step& s = p.step[i];
            if (s.gate == gate_rest) continue;
            const bool tie = i > 0 && p.step[i - 1].gate == gate_slide && note_of(p.step[i - 1]) == note_of(s);
            if (tie) continue;
            ++expected;
            if (found >= ons.size()) continue;
            const Event& e = ons[found++];
            times = times && e.at == i * 60;
            pitches = pitches && e.pitch == note_of(s);
            accents = accents && e.velocity == (s.accent ? 118 : 84);
            if (i > 0 && p.step[i - 1].gate == gate_slide) {
                ++slides;
                // The note before must still be down when this one starts: no off for it at or before this step.
                bool ended = false;
                for (auto& x : rig.events) if (!x.on && x.pitch == note_of(p.step[i - 1]) && x.at <= e.at && x.at > (i - 1) * 60) ended = true;
                if (!ended) ++overlaps;
            }
        }
        check("as many notes as the pattern has", expected == ons.size() && expected >= 6);
        check("each note on its step", times);
        check("each note at its pitch", pitches);
        check("accents loud, the rest not", accents);
        check("the first pattern has a slide to test", slides > 0);
        check("a slide overlaps the note before", slides == overlaps);
        rig.release(key0);
        rig.steps(4);
        check("letting go ends every note", rig.sounding() == 0 && rig.records.empty() && !running(rig.state));
        check("no misuse of the firmware", rig.errors == 0);
    }
    {   // Short and long gates end when they should; a rest is silent.
        Rig rig;
        Pattern p;
        build(p, rig.state.keys[0], 50, 50);
        rig.press(key0);
        rig.steps(16 * 60);
        bool ok = true;
        for (u32 i = 0; i + 1 < 16; ++i) {
            const Step& s = p.step[i];
            if (s.gate == gate_rest || s.gate == gate_slide) continue;
            const u32 lasts = s.gate == gate_short ? 15 : s.gate == gate_half ? 30 : 50, want = i * 60 + lasts;
            bool found = false;
            for (auto& e : rig.events) if (!e.on && e.pitch == note_of(s) && e.at == want) found = true;
            ok = ok && found;
        }
        check("gates: a quarter, a half and five sixths of a step", ok);
    }
    {   // Rates and swing.
        static const u32 want[5] = {120, 80, 60, 40, 30};
        bool ok = true;
        for (u32 rate = 0; rate < 5; ++rate) {
            Rig rig;
            rig.turn(p_rate, static_cast<int>(rate) - 2);
            rig.press(key0);
            rig.steps(want[rate] * 16);
            for (auto& e : rig.events) if (e.on) ok = ok && e.at % want[rate] == 0;
            ok = ok && rig.state.played == 16 && get(rig.state, p_rate) == static_cast<i32>(rate);
        }
        check("the five rates", ok);
        // Swing: 50 straight, 0 every second step half a step (30) late, 100 the same early.
        static const struct { int turn, value, late; } swings[5] = {{0, 50, 0}, {-25, 0, 30}, {25, 100, -30}, {-10, 30, 12}, {10, 70, -12}};
        for (const auto& w : swings) {
            Rig rig;
            rig.turn(p_density, 15);
            rig.turn(p_slide, -10);
            rig.shift_turn(2, w.turn);
            rig.press(key0);
            rig.steps(16 * 60);
            u32 n = 0;
            bool swung = get(rig.state, p_swing) == w.value;
            for (auto& e : rig.events) if (e.on) { swung = swung && static_cast<int>(e.at) == static_cast<int>(n) * 60 + (n & 1 ? w.late : 0); ++n; }
            check("swing moves every second step: late under 50, early over it", swung && n == 16);
        }
        Rig rig;                         // turned about while it plays, then back: on the beat again
        rig.turn(p_density, 15);
        rig.turn(p_slide, -10);
        rig.press(key0);
        for (int i = 0; i < 60; ++i) { rig.shift_turn(2, (i % 7 - 3) * 9); rig.steps(31); }
        rig.shift_turn(2, -50); rig.shift_turn(2, 25);
        rig.steps(120);
        const u32 from = rig.now;
        rig.steps(960);
        bool level = true;
        u32 notes = 0;
        for (auto& e : rig.events) if (e.on && e.at >= from) { level = level && e.at % 60 == 0; ++notes; }
        check("turning swing never moves the line off the beat", level && notes == 16);
    }
    {   // 64 steps, density as a percentage and the 64 types.
        Rig rig;
        rig.turn(p_steps, 60); rig.turn(p_type, 40);
        check("steps and type reach 64", rig.state.keys[0].length == 64 && rig.state.keys[0].type == 50);
        rig.turn(p_type, 60);
        check("and stop there", rig.state.keys[0].type == 64);
        rig.press(key0);
        bool order = true;
        for (int i = 0; i < 130; ++i) { rig.steps(i ? 60 : 30); order = order && rig.state.pos == i % 64; }
        check("64 steps play in order and come round", order);
        rig.release(key0);
        check("no misuse of the firmware", rig.errors == 0);
        Pattern p, q;
        Key key;
        first_key(key, 3);
        bool rhythm = true, apart = true, grows = true;
        for (int type = 1; type <= 64; ++type) {
            key.type = static_cast<u8>(type);
            u32 last = 0;
            for (int density = 0; density <= 100; ++density) {
                key.density = static_cast<u8>(density);
                build(p, key, 50, 50);
                u32 on = 0;
                for (u32 i = 0; i < steps_most; ++i) {
                    on += p.step[i].gate != gate_rest;
                    if (density == 50 && type > 16 && i) rhythm = rhythm && (p.step[i].gate != gate_rest) == (ag_on_rhythm(ag_kind(type), i) != 0);
                }
                grows = grows && on >= last && (density || on == 1) && (density < 100 || on == 64);
                last = on;
            }
            key.density = 70;
            build(p, key, 50, 50);
            for (int other = 1; other < type; ++other) {
                key.type = static_cast<u8>(other);
                build(q, key, 50, 50);
                apart = apart && std::memcmp(&p, &q, sizeof p) != 0;
            }
        }
        check("types 17 to 64 at 50 %: exactly the type's rhythm", rhythm);
        check("no two types alike", apart);
        check("density only adds: the first step alone at 0 %, every step at 100 %", grows);
    }
    {   // Another key: its pattern takes over on the next step and the first comes back.
        Rig rig;
        rig.press(key0);
        rig.steps(4 * 60 + 20);
        rig.press(key0 + 3);
        check("the line waits for the next step", rig.state.key == 0);
        rig.steps(41);
        check("then the new key's pattern plays, at the same place", rig.state.key == 3 && rig.state.pos == 5);
        rig.steps(2 * 60);
        rig.release(key0 + 3);
        rig.steps(60);
        check("letting go brings the first back", rig.state.key == 0 && rig.state.pos == 8 && running(rig.state));
        check("the chosen key is the last played", rig.state.chosen == 3);
        rig.release(key0);
        check("and it all stops", rig.sounding() == 0 && rig.records.empty());
        // change: loop waits for the end of the round; start begins the new pattern at its first step.
        Rig loop;
        loop.shift_turn(3, 1);
        loop.press(key0); loop.steps(4 * 60 + 20); loop.press(key0 + 1); loop.steps(6 * 60);
        const bool waited = loop.state.key == 0;
        loop.steps(6 * 60);
        check("change: loop", waited && loop.state.key == 1 && loop.state.pos == 0);
        Rig start;
        start.shift_turn(3, 2);
        start.press(key0); start.steps(4 * 60 + 20); start.press(key0 + 1); start.steps(41);
        check("change: start", start.state.key == 1 && start.state.pos == 0);
        check("no misuse of the firmware", rig.errors + loop.errors + start.errors == 0);
    }
    {   // Latch, a track's notes, Shift + key, and a stop.
        Rig rig;
        rig.shift_turn(4, 1);
        rig.press(key0); rig.steps(30); rig.release(key0); rig.steps(8 * 60);
        check("latch keeps the line going", running(rig.state) && rig.records.size() == 1 && rig.state.played >= 8);
        rig.press(key0 + 2); rig.steps(30); rig.release(key0 + 2); rig.steps(4 * 60);
        check("a new key takes the latch over", rig.state.key == 2 && rig.records.size() == 1);
        rig.press(key0 + 2); rig.steps(2); rig.release(key0 + 2); rig.steps(60);
        check("the same key again stops it", !running(rig.state) && rig.records.empty() && rig.sounding() == 0);
        rig.press(key0); rig.steps(30); rig.release(key0); rig.steps(120);
        rig.shift_turn(4, -1); rig.steps(4);
        check("so does switching latch off", !running(rig.state) && rig.records.empty() && rig.sounding() == 0);

        rig.press(key0 + 5, opxy::player::NoteSource::SequencedNote);
        check("a note of the track's pattern plays its key's pattern but leaves the chosen key", running(rig.state) && rig.state.chosen == 0);
        rig.steps(100);
        check("its pattern is the one playing", rig.state.key == 5);
        rig.press(key0 + 9, opxy::player::NoteSource::KeyboardNote, true);
        check("Shift and a key chooses it and plays nothing", rig.state.chosen == 9 && rig.records.size() == 1);
        rig.release(key0 + 9);
        rig.steps(100);
        check("the track's note still plays", rig.state.key == 5 && running(rig.state));
        rig.all_notes_off();
        rig.steps(10);
        check("a stop silences it and keeps the settings", rig.sounding() == 0 && !running(rig.state) && rig.state.chosen == 9);
        rig.release(key0 + 5);
        check("no misuse of the firmware", rig.errors == 0);
    }
    {   // A new line, the edit view, and the project's bytes.
        Rig rig;
        const Key before = rig.state.keys[0], other = rig.state.keys[1];
        rig.shift_minus();
        check("Shift and minus makes a new line in the chosen key only",
              rig.state.keys[0].seed != before.seed && rig.state.keys[1].seed == other.seed);
        rig.shift_turn(5, 1);
        rig.shift_minus();
        check("or in every key", rig.state.keys[1].seed != other.seed && rig.state.keys[23].seed != 0);
        rig.turn(p_density, 15);
        check("the make page belongs to the chosen key", rig.state.keys[0].density == 100 && rig.state.keys[1].density == 70);
        rig.shift_plus();
        Pattern was, now;
        pattern_for(was, rig.state, 0);
        rig.turn(0, 3); rig.turn(1, 2); rig.turn(2, 9); rig.turn(3, 1);
        pattern_for(now, rig.state, 0);
        check("the edit view writes the step under the cursor", rig.state.cursor == 3 && rig.state.edit_count == 1 && rig.state.edits[0].step == 3 &&
              now.step[3].gate == gate_slide && now.step[3].accent == 1 &&
              height(now.step[3], 0) > height(was.step[3], 0) && now.step[2].gate == was.step[2].gate);
        rig.turn(p_steps, 0);
        rig.shift_plus();
        rig.turn(p_steps, 60);
        rig.shift_plus();
        rig.turn(0, 60); rig.turn(3, 1);
        pattern_for(now, rig.state, 0);
        check("and reaches step 64", rig.state.cursor == 63 && now.step[63].accent == 1 && rig.state.edit_count == 2);
        rig.shift_plus();
        static u8 bytes[1024];
        const u32 size = save(rig.state, bytes, sizeof bytes);
        Rig back;
        std::memset(&back.state, 0, sizeof back.state);
        const bool loaded = load(back.state, bytes, size);
        bool same = loaded && size == save_bytes && size <= 1024 && back.state.chosen == rig.state.chosen;
        for (u32 p = key_params; p < param_count; ++p) same = same && get(back.state, p) == get(rig.state, p);
        for (u32 k = 0; k < key_count; ++k) same = same && !std::memcmp(&back.state.keys[k], &rig.state.keys[k], sizeof(Key));
        same = same && back.state.edit_count == 2 && !std::memcmp(back.state.edits, rig.state.edits, 2 * sizeof(Edit));
        check("the project's bytes bring everything back", same);
        bytes[0] = 9;
        check("bytes it can't read are refused", !load(back.state, bytes, size) && !load(back.state, bytes, 10));
        {   // The list of steps written by hand fills up without harm, and a new line empties its key's.
            State& s = back.state;
            for (u32 k = 0; k < 5; ++k) for (u32 i = 0; i < 64; ++i) write_step(s, k, i, 100);
            const bool full = s.edit_count == edits_most;
            const u32 bytes_full = save(s, bytes, sizeof bytes);
            State again;
            std::memset(&again, 0, sizeof again);
            check("a full list is saved whole", full && load(again, bytes, bytes_full) && again.edit_count == edits_most && !std::memcmp(again.edits, s.edits, sizeof s.edits));
            s.chosen = 1;
            Pattern full_line, line;
            pattern_for(full_line, s, 1);
            new_line(s);
            State fresh;
            std::memset(&fresh, 0, sizeof fresh);
            load(fresh, bytes, save(s, bytes, sizeof bytes));
            check("a new line is saved without its key's written steps", fresh.edit_count == edits_most - 64);
            undo(s);
            pattern_for(line, s, 1);
            check("and undo brings them back", !std::memcmp(&line, &full_line, sizeof line));
            new_line(s);
            for (u32 i = 0; i < 64; ++i) write_step(s, 6, i, 100);
            check("with the list full, written steps of a line that is gone give way", s.edit_count == edits_most && find_edit(s, 6, 63) < s.edit_count);
        }
        {   // The encoders' clicks: undo, the page, the line before, a new line.
            Rig r;
            r.press(key0 + 2); r.release(key0 + 2);
            Key made[9];
            made[0] = r.state.keys[2];
            for (u32 i = 1; i < 9; ++i) { r.click(3); made[i] = r.state.keys[2]; }
            bool fresh = true;
            for (u32 i = 1; i < 9; ++i) fresh = fresh && made[i].seed != made[i - 1].seed;
            check("encoder 4's click makes a new line in the chosen key", fresh && r.state.keys[3].seed == 0xac1d0000u + 3u * 0x101u);
            bool back_five = true;
            for (u32 i = 0; i < 5; ++i) { r.click(2); back_five = back_five && r.state.keys[2].seed == made[7 - i].seed; }
            check("encoder 3's click goes back through the last five lines", back_five);
            for (u32 i = 0; i < 5; ++i) r.click(0);
            check("five undos take the five back again", r.state.keys[2].seed == made[8].seed);
            r.click(0);
            check("a sixth has nothing to undo", r.state.keys[2].seed == made[8].seed);
            r.click(2);
            check("and the lines before are still there", r.state.keys[2].seed == made[7].seed);
            r.turn(p_density, 2); r.turn(p_density, 3);
            r.turn(p_gate, -4);
            check("two values turned", r.state.keys[2].density == 80 && get(r.state, p_gate) == 80);
            r.click(0);
            check("undo: the gate", get(r.state, p_gate) == 100 && r.state.keys[2].density == 80);
            r.click(0);
            check("undo: the whole turn of the density", r.state.keys[2].density == 70);
            // A step written by hand goes with its line and comes back with it.
            r.shift_plus(); r.turn(0, 5); r.turn(3, r.state.edit ? 1 : 0); r.turn(2, 9); r.shift_plus();
            Pattern written, seen;
            pattern_for(written, r.state, 2);
            r.click(3); r.click(2);
            pattern_for(seen, r.state, 2);
            check("the line before comes back with its written steps", !std::memcmp(&seen, &written, sizeof seen));
            r.click(0); r.click(0);
            pattern_for(seen, r.state, 2);
            check("and so it does undone", !std::memcmp(&seen, &written, sizeof seen));
            r.click(0);
            check("undo: one written value at a time", r.state.edit_count == 1);
            r.shift_turn(5, 1);
            Key all[key_count];
            std::memcpy(all, r.state.keys, sizeof all);
            r.shift_minus();
            u32 changed = 0;
            for (u32 k = 0; k < key_count; ++k) changed += all[k].seed != r.state.keys[k].seed;
            r.click(2);
            const bool one = r.state.keys[2].seed == all[2].seed && r.state.keys[3].seed != all[3].seed;
            r.click(0); r.click(0);
            check("a new line in every key: one key goes back alone, undo takes them all back", changed == key_count && one && !std::memcmp(all, r.state.keys, sizeof all));
            check("no misuse of the firmware by clicks", r.errors == 0);
        }
        {   // A project of version 1: patterns, written steps and settings carry over.
            static u8 v1[974];
            std::memset(v1, 0, sizeof v1);
            v1[0] = 1; v1[1] = 2;
            v1[2 + p_swing - key_params] = 40; v1[2 + p_gate - key_params] = 100;
            u8* k2 = v1 + 14 + 2 * 40;
            k2[0] = 0x78; k2[1] = 0x56; k2[2] = 0x34; k2[3] = 0x12;
            k2[4] = (13 - 1) | (12 - 1) << 4; k2[5] = (7 - 1) | 3 << 4; k2[6] = 1 << 5;
            Step written = {4, 1, 1, gate_slide};
            const u16 word = pack(written);
            k2[8 + 10] = static_cast<u8>(word); k2[8 + 11] = static_cast<u8>(word >> 8);
            State s;
            std::memset(&s, 0, sizeof s);
            const bool read = load(s, v1, sizeof v1);
            const Key& key = s.keys[2];
            Pattern p;
            pattern_for(p, s, 2);
            check("a project of version 1 is read: density 12 of 16 is 75 %, swing 40 is 30", read && s.chosen == 2 && key.seed == 0x12345678u &&
                  key.type == 13 && key.density == 75 && key.length == 7 && key.range == 3 && get(s, p_swing) == 30 &&
                  s.edit_count == 1 && p.step[5].degree == 4 && p.step[5].octave == 1 && p.step[5].accent && p.step[5].gate == gate_slide);
        }
        rig.shift_turn(6, -30);
        check("values stop at their ends", get(rig.state, p_trans) == -24);
    }
    {   // Every key, many settings, a long time: no stuck or doubled notes, few notes down at once.
        u32 errors = 0, most = 0, updates = 0, notes = 0;
        for (u32 k = 0; k < key_count; ++k) {
            Rig rig;
            rig.turn(p_gate, static_cast<int>(k % 5) * 8 - 10);           // short to very long gates
            rig.turn(p_slide, static_cast<int>(k % 3) * 5);               // more slides
            rig.turn(p_rate, static_cast<int>(k % 5) - 2);
            rig.shift_turn(0, static_cast<int>(k % 13) - 1);              // root: the key, or C to B
            rig.shift_turn(1, static_cast<int>(k % 12));
            rig.shift_turn(7, static_cast<int>(k % 4));
            rig.shift_turn(2, static_cast<int>(k % 7) * 8 - 24);
            rig.turn(p_type, static_cast<int>(k) * 2);
            rig.turn(p_steps, static_cast<int>(k) * 2);
            rig.press(key0 + k);
            rig.steps(3000);
            rig.press(key0 + ((k + 7) % 24));
            rig.steps(3000);
            rig.shift_minus();
            rig.steps(3000);
            rig.release(key0 + ((k + 7) % 24));
            rig.steps(3000);
            rig.release(key0 + k);
            rig.steps(10);
            errors += rig.errors + rig.sounding() + static_cast<u32>(rig.records.size());
            if (rig.most_down > most) most = rig.most_down;
            if (rig.updates_most > updates) updates = rig.updates_most;
            for (auto& e : rig.events) notes += e.on;
        }
        check("every key, mixed settings: nothing stuck, doubled or misused", errors == 0);
        check("never more than eight notes down, never more than eight updates a step", most <= 8 && updates < 8);
        check("and it played", notes > 2000);
        std::printf("acid seq: %u notes, at most %u down at once, at most %u updates a step\n", notes, most, updates);
    }
    {   // A key held for an hour of steps: the keep-alive tone never sounds.
        Rig rig;
        rig.turn(p_density, -30);        // a sparse line
        rig.press(key0);
        rig.press(key0 + 1);
        rig.steps(600000);
        rig.release(key0 + 1);
        rig.release(key0);
        check("held for 600,000 steps: the keep-alive tones never sound", rig.errors == 0 && rig.sounding() == 0);
    }
    check("State fits a player's 2048 bytes", sizeof(State) <= 2048);
    if (!failures) std::puts("acid seq: all player checks passed");
    return failures ? 1 : 0;
}
