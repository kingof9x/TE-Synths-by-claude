// Acid seq for the OP-XY: a note player that keeps a 303-style line on every key.
//
// It works like the OP-1's finger sequencer. Each of the 24 keys holds a generated pattern of its
// own; the key held is the pattern playing, another key changes to its pattern without stopping the
// line, and a note on the track's own pattern acts like a held key, so the OP-XY's sequencer can
// chain the patterns into a song. Accents go out as loud notes and slides as overlapping notes.
//
// How it reaches the instrument. A player's tones belong to a held key (a "root") and end together
// when the key does, and the SDK offers two changes to a held root: Replace (end its tones, start
// the given ones) and Add (start more, keeping the others). So:
//   - a plain note is a Replace;
//   - a slide is an Add: the new note starts while the old one still sounds, which a synth set to
//     mono or legato plays as a glide. The old note stays down under it until the next plain note
//     or the end of the gate, when a Replace ends them all;
//   - the end of a note is a Replace with nothing to sound.
// A root with no tones is forgotten by the firmware and can't be given new ones, so every Replace
// carries one "keep-alive" tone due 65,535 steps later (about two minutes at 120 bpm), which is
// replaced again long before it would sound.
//
// Every value lives in State and is saved with the project: the encoders are read as turns, not as
// control words, because the first four belong to whichever key is chosen.
//
// The encoders' clicks, as on our other two devices: 1 undoes the last change (a whole turn or a
// click, five of them kept), 2 turns the page, 3 brings back the chosen key's previous line and 4
// makes it a new one. The SDK would switch pages with any click, so the player keeps its own page.
#include <opxy/player.hpp>
#include "core.h"

namespace acidseq {
using opxy::i16;
using opxy::player::Controls;
using opxy::player::Plan;
using opxy::player::Tone;
using opxy::player::Update;

enum Param {
    p_type, p_density, p_steps, p_octaves,     // page 1, "make": the chosen key's own
    p_accent, p_slide, p_gate, p_rate,         // page 2, "play"
    p_root, p_scale, p_swing, p_change,        // Shift on page 1
    p_latch, p_fill, p_trans, p_dir,           // Shift on page 2
    param_count
};
enum { key_params = 4, global_count = param_count - key_params };
enum { change_step, change_loop, change_restart };
enum { dir_forward, dir_backward, dir_pendulum, dir_random };

struct Limits { i16 low, high, first, detent; char label[8]; };
static const Limits limits[param_count] = {
    {1, types_most, 10, 1, "type"}, {0, 100, 70, 2, "density"}, {1, steps_most, 16, 1, "steps"},  {0, 4, 2, 1, "octaves"},
    {0, 100, 50, 5, "accent"}, {0, 100, 50, 5, "slide"},  {10, 200, 100, 5, "gate"}, {0, 4, 2, 1, "rate"},
    {0, 12, 1, 1, "root"},     {0, scale_count - 1, 0, 1, "scale"}, {0, 100, 50, 2, "swing"}, {0, 2, 0, 1, "change"},
    {0, 1, 0, 1, "play"},      {0, 1, 0, 1, "new"},       {-24, 24, 0, 1, "trans"}, {0, 3, 0, 1, "dir"},
};

// Player steps (240 a quarter note) in one pattern step: 1/8, 1/8 triplet, 1/16, 1/16 triplet, 1/32.
static const u32 rate_steps[5] = {120, 80, 60, 40, 30};
static const u32 never = 0xffffffffu;
static const u32 keep_alive_delay = 0xffff, refresh_after = 40000;   // player steps
static const u32 accent_velocity = 118, plain_velocity = 84;
static const i32 fixed_c = 36;        // root "c" is C2
enum { roots_most = 8, record_most = 7, queue_most = 4 };

struct Root { u8 note, held, drop, spare; u32 age; };      // a key or track note the firmware holds for us
struct Emit { u8 root, add, sounds, pitch, velocity; };     // one change to a root's tones

// The lines keys had before the ones they have, oldest first. One made in every key at once keeps no
// copies: its seeds were mixed with one number, `was.seed`, which takes them back, and `keys` has a
// bit for each key that still can go back.
struct Past { Key was; u32 keys; u8 key, tag; };
enum { every_key = 0xff, past_most = 20 };
// The last changes, for undo, oldest first.
enum ChangeKind { change_global, change_key_value, change_step_edit, change_new, change_every, change_back };
struct Change { Key was; u16 word; u8 kind, key, at, tag, past_tag, had; };
enum { undo_most = 5, tag_shift = 10, tags = 63 };      // an edit's word has 10 bits of step; a tag above them hides it

struct State {
    Key keys[key_count];
    Edit edits[edits_most];            // steps written by hand, in no order
    i16 global[global_count];
    u8 ready, chosen, edit, cursor;
    u8 last_minus, last_plus, root_count, queued;
    u16 edit_count;
    u16 odd;                           // the next step is the second of a pair, the one swing moves
    i32 shift_seen[4];
    Root roots[roots_most];            // oldest first: the last one's pattern plays
    Emit queue[queue_most];
    u32 running, clock, due;
    u32 pair_end;                      // when the pair of steps playing ends, wherever swing puts its second
    u32 next_at, off_at;               // when the next step plays; when the sounding note ends (never: it slides on)
    i32 sounding;                      // the note sounding, -1 for none
    u8 tone_root, record_count, keep_alive, force;
    u8 record[8];                      // the notes down on tone_root
    i32 key, pos, heading;             // the key whose pattern plays (-1 before the first step), the step last played
    u32 played, loop_step, rng, entropy;
    i32 shown;                         // for the page: the step last played, -1 when stopped
    u32 step_serial;
    u8 page;                           // the page the encoders are on: 0 make, 1 play
    u8 clicks[4];                      // the click counts seen last
    u8 undo_count, past_count, tag;
    u8 turning;                        // the value under way (its place + 1): its whole turn is one change
    u32 turned_at;
    Change undo[undo_most];
    Past past[past_most];
};

// ------------------------------------------------------------------ values

static inline i32 get(const State& s, u32 param) {
    if (param >= param_count) return 0;
    if (param >= key_params) return s.global[param - key_params];
    const Key& key = s.keys[s.chosen < key_count ? s.chosen : 0];
    return param == p_type ? key.type : param == p_density ? key.density : param == p_steps ? key.length : key.range;
}

static inline void set(State& s, u32 param, i32 value) {
    value = clamp(value, limits[param].low, limits[param].high);
    if (param >= key_params) { s.global[param - key_params] = static_cast<i16>(value); return; }
    Key& key = s.keys[s.chosen < key_count ? s.chosen : 0];
    (param == p_type ? key.type : param == p_density ? key.density : param == p_steps ? key.length : key.range) = static_cast<u8>(value);
}

static inline void first_values(State& s) {
    for (u32 k = 0; k < key_count; ++k) first_key(s.keys[k], k);
    for (u32 p = key_params; p < param_count; ++p) s.global[p - key_params] = limits[p].first;
    s.chosen = 0; s.edit = 0; s.cursor = 0; s.edit_count = 0;
    s.sounding = -1; s.key = -1; s.pos = -1; s.shown = -1; s.heading = 1;
    s.off_at = never; s.rng = 0x5eed1234u; s.entropy = 0x0ac1d5e9u;
    s.ready = 1;
}

// Which of the 24 patterns a note plays: the lowest key (F) at the keyboard's home octave is the first.
static inline u32 pattern_of(u32 note) {
    u32 k = (note & 127u) + 19u;
    while (k >= key_count) k -= key_count;
    return k;
}

// A step written by hand whose line is gone is hidden, not lost: the tag of the change that took the
// line stands above its ten bits, and the line coming back brings its steps back. Hidden steps give
// way when the list is full or their tag comes round again.
static inline bool hidden(const Edit& e) { return e.word >> tag_shift != 0; }

static inline void forget_hidden(State& s, u32 tag) {      // tag 0: every hidden step
    u32 kept = 0;
    for (u32 i = 0; i < s.edit_count; ++i) {
        const u32 its = static_cast<u32>(s.edits[i].word) >> tag_shift;
        if (!its || (tag && its != tag)) s.edits[kept++] = s.edits[i];
    }
    s.edit_count = static_cast<u16>(kept);
}
static inline void hide_edits(State& s, u32 key, u32 tag) {
    for (u32 i = 0; i < s.edit_count; ++i)
        if (s.edits[i].key == key && !hidden(s.edits[i])) s.edits[i].word = static_cast<u16>(s.edits[i].word | tag << tag_shift);
}
static inline void show_edits(State& s, u32 key, u32 tag) {
    for (u32 i = 0; i < s.edit_count; ++i)
        if (s.edits[i].key == key && static_cast<u32>(s.edits[i].word) >> tag_shift == tag) s.edits[i].word &= (1u << tag_shift) - 1u;
}
static inline u8 next_tag(State& s) {
    s.tag = static_cast<u8>(s.tag >= tags ? 1 : s.tag + 1);
    forget_hidden(s, s.tag);
    return s.tag;
}

// A key's pattern as it plays: generated, with the steps written by hand over it.
static inline void pattern_for(Pattern& p, const State& s, u32 key) {
    build(p, s.keys[key], get(s, p_accent), get(s, p_slide));
    for (u32 i = 0; i < s.edit_count; ++i)
        if (s.edits[i].key == key && !hidden(s.edits[i]) && s.edits[i].step < steps_most) p.step[s.edits[i].step] = unpack(s.edits[i].word);
}

// Where a key's step stands in the list of those written by hand; the list's end when it doesn't.
static inline u32 find_edit(const State& s, u32 key, u32 step) {
    u32 i = 0;
    while (i < s.edit_count && (s.edits[i].key != key || s.edits[i].step != step || hidden(s.edits[i]))) ++i;
    return i;
}

// Writes a step by hand. With the list full only steps already in it can change.
static inline void write_step(State& s, u32 key, u32 step, u16 word) {
    u32 i = find_edit(s, key, step);
    if (i >= edits_most) { forget_hidden(s, 0); i = s.edit_count; }
    if (i >= edits_most) return;
    if (i == s.edit_count) ++s.edit_count;
    s.edits[i].key = static_cast<u8>(key); s.edits[i].step = static_cast<u8>(step); s.edits[i].word = word;
}
static inline void remove_step(State& s, u32 key, u32 step) {
    const u32 i = find_edit(s, key, step);
    if (i < s.edit_count) s.edits[i] = s.edits[--s.edit_count];
}

// ------------------------------------------------------------------ changes, undone and brought back

static inline Change& remember(State& s, u32 kind, u32 key) {
    if (s.undo_count == undo_most) {
        for (u32 i = 0; i + 1 < undo_most; ++i) s.undo[i] = s.undo[i + 1];
        --s.undo_count;
    }
    Change& c = s.undo[s.undo_count++];
    c = Change();
    c.kind = static_cast<u8>(kind); c.key = static_cast<u8>(key);
    if (key < key_count) c.was = s.keys[key];
    return c;
}

static inline void keep_past(State& s, const Past& past) {
    if (s.past_count == past_most) {
        for (u32 i = 0; i + 1 < past_most; ++i) s.past[i] = s.past[i + 1];
        --s.past_count;
    }
    s.past[s.past_count++] = past;
}
static inline void drop_past(State& s, u32 at) {
    for (u32 i = at; i + 1 < s.past_count; ++i) s.past[i] = s.past[i + 1];
    --s.past_count;
}
// The newest line a key can go back to; the list's end for none.
static inline u32 find_past(const State& s, u32 key) {
    for (u32 i = s.past_count; i-- > 0;)
        if (s.past[i].key == key || (s.past[i].key == every_key && (s.past[i].keys >> key & 1u))) return i;
    return s.past_count;
}
// What a new line in every key mixes into one key's seed; the same again takes it out.
static inline u32 mixed_in(u32 entropy, u32 key) { return mix(entropy + key * 0x101u) | 1u; }

static inline u32 next_entropy(State& s) { return s.entropy = mix(s.entropy + s.clock * 0x9e3779b9u + 0x7f4a7c15u); }

static inline void new_line(State& s) {
    const u32 k = s.chosen < key_count ? s.chosen : 0, entropy = next_entropy(s);
    Change& c = remember(s, change_new, k);
    c.tag = next_tag(s);
    Past past = {s.keys[k], 0, static_cast<u8>(k), c.tag};
    keep_past(s, past);
    s.keys[k].seed ^= mixed_in(entropy, k);
    hide_edits(s, k, c.tag);
}
static inline void new_line_everywhere(State& s) {
    const u32 entropy = next_entropy(s);
    Change& c = remember(s, change_every, every_key);
    c.was.seed = entropy;
    c.tag = next_tag(s);
    Past past = {c.was, (1u << key_count) - 1u, every_key, c.tag};
    keep_past(s, past);
    for (u32 k = 0; k < key_count; ++k) { s.keys[k].seed ^= mixed_in(entropy, k); hide_edits(s, k, c.tag); }
}

// The chosen key's line before this one, with the steps written into it by hand.
static inline void previous_line(State& s) {
    const u32 k = s.chosen < key_count ? s.chosen : 0, at = find_past(s, k);
    if (at >= s.past_count) return;
    Change& c = remember(s, change_back, k);
    c.tag = next_tag(s);
    c.past_tag = s.past[at].tag;
    hide_edits(s, k, c.tag);
    show_edits(s, k, c.past_tag);
    if (s.past[at].key == every_key) {
        s.keys[k].seed ^= mixed_in(s.past[at].was.seed, k);
        s.past[at].keys &= ~(1u << k);
        if (!s.past[at].keys) drop_past(s, at);
    } else {
        s.keys[k] = s.past[at].was;
        drop_past(s, at);
    }
}

static inline void undo(State& s) {
    if (!s.undo_count) return;
    const Change c = s.undo[--s.undo_count];
    const u32 k = c.key;
    switch (c.kind) {
    case change_global: s.global[c.at] = static_cast<i16>(c.word); break;
    case change_key_value: s.keys[k] = c.was; break;
    case change_step_edit:
        if (c.had) write_step(s, k, c.at, c.word);
        else remove_step(s, k, c.at);
        break;
    case change_new:
        s.keys[k] = c.was;
        for (u32 i = 0; i < s.edit_count;) if (s.edits[i].key == k && !hidden(s.edits[i])) s.edits[i] = s.edits[--s.edit_count]; else ++i;
        show_edits(s, k, c.tag);
        for (u32 i = 0; i < s.past_count; ++i) if (s.past[i].tag == c.tag) { drop_past(s, i); break; }
        break;
    case change_every:
        for (u32 i = 0; i < key_count; ++i) { s.keys[i].seed ^= mixed_in(c.was.seed, i); show_edits(s, i, c.tag); }
        for (u32 i = 0; i < s.past_count; ++i) if (s.past[i].tag == c.tag) { drop_past(s, i); break; }
        break;
    default: {                                             // a line brought back: it goes back among the ones before
        Past past = {s.keys[k], 0, static_cast<u8>(k), c.past_tag};
        keep_past(s, past);
        s.keys[k] = c.was;
        hide_edits(s, k, c.past_tag);
        show_edits(s, k, c.tag);
    }
    }
}

// A value turned. The turn of one knob, however long, is one change; a second's rest while a line
// plays, or anything else done, ends it.
enum { turn_rest = 480 };
static inline bool still_turning(State& s, u32 place) {
    const bool same = s.turning == place + 1 && s.clock - s.turned_at < turn_rest;
    s.turning = static_cast<u8>(place + 1);
    s.turned_at = s.clock;
    return same;
}
static inline void turn(State& s, u32 param, i32 value) {
    value = clamp(value, limits[param].low, limits[param].high);
    if (value == get(s, param)) return;
    if (!still_turning(s, param)) {
        if (param < key_params) remember(s, change_key_value, s.chosen < key_count ? s.chosen : 0);
        else {
            Change& c = remember(s, change_global, every_key);
            c.at = static_cast<u8>(param - key_params);
            c.word = static_cast<u16>(s.global[param - key_params]);
        }
    }
    set(s, param, value);
}

// The edit view: encoder 1 walks the steps, 2 moves the step up and down the scale, 3 sets its
// length (rest, short, half, long, slide) and 4 its accent.
static inline void edit_turn(State& s, u32 encoder, i32 detents) {
    const u32 key = s.chosen < key_count ? s.chosen : 0;
    const i32 last = clamp(s.keys[key].length, 1, steps_most) - 1;
    if (encoder == 0) { s.cursor = static_cast<u8>(clamp(static_cast<i32>(s.cursor) + detents, 0, last)); return; }
    const u32 at = static_cast<u32>(clamp(s.cursor, 0, last));
    Pattern pattern;
    pattern_for(pattern, s, key);
    Step step = pattern.step[at];
    if (encoder == 1) {
        const i32 count = scales[clamp(get(s, p_scale), 0, scale_count - 1)].count;
        i32 degree = step.degree, octave = step.octave;
        while (degree < 0) { degree += count; --octave; }
        while (degree >= count) { degree -= count; ++octave; }
        degree += clamp(detents, -24, 24);
        while (degree < 0) { degree += count; --octave; }
        while (degree >= count) { degree -= count; ++octave; }
        if (octave < -1) { octave = -1; degree = 0; }
        if (octave > 2) { octave = 2; degree = count - 1; }
        step.degree = static_cast<i8>(degree);
        step.octave = static_cast<i8>(octave);
    } else if (encoder == 2) {
        step.gate = static_cast<u8>(clamp(static_cast<i32>(step.gate) + detents, 0, gate_count - 1));
    } else {
        step.accent = detents > 0 ? 1 : 0;
    }
    if (!still_turning(s, param_count + encoder) || s.undo[s.undo_count - 1].at != at) {
        const u32 has = find_edit(s, key, at);
        Change& c = remember(s, change_step_edit, key);
        c.at = static_cast<u8>(at);
        c.had = has < s.edit_count;
        c.word = c.had ? s.edits[has].word : 0;
    }
    write_step(s, key, at, pack(step));
}

// Reads what the hands did since the last look: the encoders' clicks, Shift + minus (a new line, in
// every key if asked), Shift + plus (the edit view), turns with Shift (the Shift row of the page) and
// turns without (the page, or the edit view).
static inline void take_controls(State& s, const Controls& c) {
    if (!s.ready) first_values(s);
    for (u32 i = 0; i < 4; ++i) {
        if (c.clicks[i] == s.clicks[i]) continue;
        s.clicks[i] = c.clicks[i];
        s.turning = 0;
        if (i == 0) undo(s);
        else if (i == 1) s.page ^= 1;
        else if (i == 2) previous_line(s);
        else new_line(s);
    }
    if (opxy::player::hasShiftButtons()) {
        const u8 minus = c.shift_presses[opxy::player::minus_button], plus = c.shift_presses[opxy::player::plus_button];
        if (minus != s.last_minus) { s.last_minus = minus; s.turning = 0; if (get(s, p_fill)) new_line_everywhere(s); else new_line(s); }
        if (plus != s.last_plus) { s.last_plus = plus; s.edit ^= 1; s.turning = 0; }
    }
    const u32 row = s.page ? 4u : 0u;
    for (u32 i = 0; i < 4; ++i) {
        const i32 moved = c.shift_turns[i] - s.shift_seen[i];
        s.shift_seen[i] = c.shift_turns[i];
        const u32 param = p_root + row + i;
        if (moved) turn(s, param, get(s, param) + clamp(moved, -64, 64) * limits[param].detent);
    }
    if (opxy::player::hasEncoderTurns()) {
        for (u32 i = 0; i < 4; ++i) {
            const i32 moved = clamp(c.turned[i], -64, 64);
            if (!moved) continue;
            if (s.edit) edit_turn(s, i, moved);
            else turn(s, row + i, get(s, row + i) + moved * limits[row + i].detent);
        }
    }
    const i32 last = clamp(s.keys[s.chosen < key_count ? s.chosen : 0].length, 1, steps_most) - 1;
    if (s.cursor > last) s.cursor = static_cast<u8>(last);
    // Latch switched off: what it kept running with no key down stops.
    if (!get(s, p_latch)) for (u32 i = 0; i < s.root_count; ++i) if (!s.roots[i].held) s.roots[i].drop = 1;
}

// ------------------------------------------------------------------ roots and tones

static inline i32 find_root(const State& s, u32 note) {
    for (u32 i = 0; i < s.root_count; ++i) if (s.roots[i].note == note) return static_cast<i32>(i);
    return -1;
}

static inline void forget_tones(State& s) {
    s.sounding = -1; s.off_at = never; s.record_count = 0; s.force = 0;
}

static inline void stop(State& s) {
    s.running = 0; s.shown = -1; s.key = -1;
    forget_tones(s);
}

static inline void remove_root(State& s, u32 at) {
    if (s.roots[at].note == s.tone_root) forget_tones(s);
    for (u32 i = at; i + 1 < s.root_count; ++i) s.roots[i] = s.roots[i + 1];
    --s.root_count;
    if (!s.root_count) stop(s);
}

static inline void emit(State& s, u32 root, bool add, bool sounds, u32 pitch, u32 velocity) {
    if (s.queued >= queue_most) return;
    Emit& e = s.queue[s.queued++];
    e.root = static_cast<u8>(root); e.add = add; e.sounds = sounds;
    e.pitch = static_cast<u8>(pitch); e.velocity = static_cast<u8>(velocity);
}

// Ends whatever sounds, leaving its root held.
static inline void silence(State& s) {
    const i32 at = s.sounding >= 0 || s.record_count ? find_root(s, s.tone_root) : -1;
    if (at >= 0) { emit(s, s.tone_root, false, false, 0, 0); s.roots[at].age = 0; }
    forget_tones(s);
}

static inline void fill(Update& update, const Emit& e, State& s) {
    update.root = e.root;
    update.mode = e.add ? opxy::player::UpdateMode::Add : opxy::player::UpdateMode::Replace;
    Plan& plan = update.plan;
    plan.count = 0;
    if (e.sounds) {
        Tone& tone = plan.tones[plan.count++];
        tone.pitch = e.pitch; tone.velocity = e.velocity; tone.delay = 0;
    }
    if (!e.add) {
        s.keep_alive = e.sounds && e.pitch == 0 ? 1 : 0;
        Tone& tone = plan.tones[plan.count++];
        tone.pitch = s.keep_alive; tone.velocity = 1; tone.delay = keep_alive_delay;
    }
}

// ------------------------------------------------------------------ the line

static inline i32 next_position(State& s, i32 length) {
    const i32 dir = get(s, p_dir);
    i32 pos = s.pos;
    if (s.played == 0 || pos < 0 || pos >= length) {
        s.heading = 1;
        if (dir == dir_backward) return length - 1;
        if (dir == dir_random) { s.rng = mix(s.rng + 1u); return static_cast<i32>(below(s.rng, static_cast<u32>(length))); }
        return 0;
    }
    switch (dir) {
    case dir_backward: return pos == 0 ? length - 1 : pos - 1;
    case dir_pendulum:
        if (length == 1) return 0;
        pos += s.heading;
        if (pos >= length) { s.heading = -1; pos = length - 2; }
        else if (pos < 0) { s.heading = 1; pos = 1; }
        return pos;
    case dir_random: s.rng = mix(s.rng + 1u); return static_cast<i32>(below(s.rng, static_cast<u32>(length)));
    default: return pos + 1 >= length ? 0 : pos + 1;
    }
}

// Another key was asked for: its pattern takes over now, or waits for the loop's top.
static inline void change_key(State& s, i32 asked) {
    if (asked == s.key) return;
    const i32 change = get(s, p_change);
    if (s.key >= 0 && change == change_loop && s.loop_step != 0) return;
    if (s.key < 0 || change != change_step) { s.pos = -1; s.loop_step = 0; s.played = 0; }
    s.key = asked;
}

static inline void play_step(State& s, const Pattern& pattern, const Root& active, u32 now, u32 step_length) {
    const i32 length = clamp(pattern.length, 1, steps_most);
    const i32 pos = next_position(s, length);
    s.pos = s.shown = pos;
    ++s.step_serial;
    const Step& step = pattern.step[pos];
    if (step.gate == gate_rest) {
        if (s.sounding >= 0 && s.off_at == never) silence(s);     // a slide ends at a rest
        return;
    }
    const i32 root = get(s, p_root) == 0 ? static_cast<i32>(active.note) : fixed_c + get(s, p_root) - 1;
    i32 note = root + get(s, p_trans) + height(step, static_cast<u32>(get(s, p_scale)));
    while (note > 127) note -= 12;
    while (note < 0) note += 12;
    const u32 velocity = step.accent ? accent_velocity : plain_velocity;
    if (s.sounding >= 0 && s.tone_root != active.note) silence(s);   // the line moved to another key
    const bool held = s.sounding >= 0;
    bool known = static_cast<u32>(note) == s.keep_alive;
    for (u32 i = 0; i < s.record_count; ++i) known = known || s.record[i] == note;
    if (held && s.sounding == note && s.off_at == never && !s.force) {
        // a tie: the note goes on
    } else if (held && s.sounding != note && !known && s.record_count < record_most && !s.force) {
        emit(s, active.note, true, true, static_cast<u32>(note), velocity);       // legato: a slide
        s.record[s.record_count++] = static_cast<u8>(note);
    } else {
        emit(s, active.note, false, true, static_cast<u32>(note), velocity);
        s.record[0] = static_cast<u8>(note);
        s.record_count = 1;
        s.force = 0;
        const i32 at = find_root(s, active.note);
        if (at >= 0) s.roots[at].age = 0;
    }
    s.sounding = note;
    s.tone_root = active.note;
    if (step.gate == gate_slide) s.off_at = never;
    else {
        static const u32 base[4] = {0, 6, 12, 20};                // short, half and long, in 24ths of a step
        u32 lasts = step_length * base[step.gate] * static_cast<u32>(get(s, p_gate)) / 2400u;
        if (lasts < 1) lasts = 1;
        s.off_at = now + lasts;
    }
}

// Once a player step: end the note that is over, play the pattern step that is due.
static inline void sequence(State& s) {
    const u32 now = s.clock;
    u32 refreshed = 0;
    for (u32 i = 0; i < s.root_count; ++i) {
        Root& root = s.roots[i];
        if (++root.age < refresh_after) continue;
        if (root.note == s.tone_root && s.sounding >= 0) { s.force = 1; continue; }   // at its next note
        if (refreshed++) continue;
        emit(s, root.note, false, false, 0, 0);
        root.age = 0;
    }
    if (s.sounding >= 0 && s.off_at != never && static_cast<i32>(now - s.off_at) >= 0) silence(s);
    if (static_cast<i32>(now - s.next_at) < 0) return;
    if (!s.root_count) { stop(s); return; }
    const Root active = s.roots[s.root_count - 1];
    change_key(s, static_cast<i32>(pattern_of(active.note)));
    Pattern pattern;
    pattern_for(pattern, s, static_cast<u32>(s.key));
    // Swing moves the second step of a pair: later under 50, earlier over it, half a step at most.
    // The pair keeps its length, so turning the knob while it plays never moves the line off the beat.
    if (!s.odd) {
        const u32 base = rate_steps[clamp(get(s, p_rate), 0, 4)];
        s.pair_end = s.next_at + 2u * base;
        s.next_at += base / 2u + static_cast<u32>(100 - clamp(get(s, p_swing), 0, 100)) * base / 100u;
    } else s.next_at = s.pair_end;
    s.odd ^= 1;
    const u32 step_length = s.next_at - now;
    play_step(s, pattern, active, now, step_length);
    if (++s.loop_step >= static_cast<u32>(clamp(pattern.length, 1, steps_most))) s.loop_step = 0;
    ++s.played;
}

// ------------------------------------------------------------------ what the SDK calls

inline bool press(State& s, const Controls& c, u32 note, u32, Plan& plan) {
    take_controls(s, c);
    plan.count = 0;
    note &= 127u;
    const bool live = !opxy::player::hasNoteSource() || c.note_source != opxy::player::NoteSource::SequencedNote;
    if (live) {
        if (s.chosen != pattern_of(note)) s.turning = 0;
        s.chosen = static_cast<u8>(pattern_of(note));
        if (c.isShiftHeld()) return true;                 // Shift + key: choose it for the knobs, play nothing
    }
    const i32 at = find_root(s, note);
    if (at >= 0) {
        if (!s.roots[at].held) s.roots[at].drop = 1;       // the latched key again: it stops
        return true;
    }
    if (s.root_count >= roots_most) return true;
    // Latched lines give way to the new key.
    for (u32 i = 0; i < s.root_count; ++i) if (!s.roots[i].held) s.roots[i].drop = 1;
    Root& root = s.roots[s.root_count++];
    root.note = static_cast<u8>(note); root.held = 1; root.drop = 0; root.spare = 0; root.age = 0;
    Tone& tone = plan.tones[plan.count++];
    tone.pitch = 0; tone.velocity = 1; tone.delay = keep_alive_delay;
    if (!s.running) {
        s.running = 1;
        s.next_at = s.clock + 1;                           // the first note starts on the next player step
        s.pos = -1; s.heading = 1; s.played = 0; s.loop_step = 0; s.key = -1; s.odd = 0;
    }
    return true;
}

inline bool release(State& s, u32 note) {
    const i32 at = find_root(s, note & 127u);
    if (at < 0) return true;                               // a key taken without a sound
    u32 others = 0;
    for (u32 i = 0; i < s.root_count; ++i) if (static_cast<i32>(i) != at && s.roots[i].held) ++others;
    if (s.ready && get(s, p_latch) && !others && !s.roots[at].drop) {
        s.roots[at].held = 0;                              // latch: the firmware keeps the root, the line goes on
        return true;
    }
    remove_root(s, static_cast<u32>(at));                  // the firmware ends its tones
    return false;
}

inline bool update(State& s, const Controls& c, Update& update) {
    take_controls(s, c);
    for (u32 i = 0; i < s.root_count; ++i) {
        if (!s.roots[i].drop) continue;
        Emit e = {s.roots[i].note, 0, 0, 0, 0};
        fill(update, e, s);
        update.plan.count = 0;                             // nothing left: the firmware forgets the root
        remove_root(s, i);
        return true;
    }
    if (s.due && !s.queued) {
        s.due = 0;
        if (s.running) sequence(s);
    }
    if (!s.queued) return false;
    fill(update, s.queue[0], s);
    for (u32 i = 1; i < s.queued; ++i) s.queue[i - 1] = s.queue[i];
    --s.queued;
    return true;
}

inline bool running(const State& s) { return s.running != 0; }

inline void step(State& s) { ++s.clock; s.due = 1; }

// Stop, all-notes-off: nothing is held any more; every setting and pattern stays.
inline void reset(State& s) {
    s.root_count = 0; s.queued = 0; s.due = 0;
    stop(s);
}

// Every encoder is read as turns: none edits its control word.
inline u32 turns_only(const State&) { return 0xfu; }

// ------------------------------------------------------------------ the project's bytes

// Version 2: the version, the chosen key, the settings, 8 bytes a key, how many steps were
// written by hand (2 bytes) and each of those in 3 (key, step and the packed step in 5, 6 and 10
// bits). Version 1 held 16 steps a key, density in 16ths and a swing that was only late.
enum { save_version = 2, save_head = 2 + global_count, save_bytes = save_head + key_count * 8 + 2 + edits_most * 3 };
enum { old_version = 1, old_steps = 16, old_bytes = save_head + key_count * 40 };

inline u32 save(const State& s, u8* out, u32 capacity) {
    if (!s.ready) return 0;
    if (capacity < save_bytes) return save_bytes;
    u8* at = out;
    *at++ = save_version;
    *at++ = s.chosen;
    for (u32 i = 0; i < global_count; ++i) *at++ = static_cast<u8>(s.global[i]);
    for (u32 k = 0; k < key_count; ++k) {
        const Key& key = s.keys[k];
        for (u32 b = 0; b < 4; ++b) *at++ = static_cast<u8>(key.seed >> (8 * b));
        *at++ = key.type; *at++ = key.density; *at++ = key.length; *at++ = key.range;
    }
    u8* const total = at;
    at += 2;
    u32 count = 0;
    for (u32 i = 0; i < s.edit_count; ++i) {
        const Edit& e = s.edits[i];
        if (hidden(e)) continue;                           // undo and the lines before are not saved
        const u32 word = e.key | static_cast<u32>(e.step) << 5 | static_cast<u32>(e.word) << 11;
        for (u32 b = 0; b < 3; ++b) *at++ = static_cast<u8>(word >> (8 * b));
        ++count;
    }
    while (at < out + save_bytes) *at++ = 0;
    total[0] = static_cast<u8>(count); total[1] = static_cast<u8>(count >> 8);
    return save_bytes;
}

inline bool load(State& s, const u8* in, u32 size) {
    if (size < 1) return false;
    const bool old = in[0] == old_version;
    if (size != (old ? static_cast<u32>(old_bytes) : static_cast<u32>(save_bytes)) || (!old && in[0] != save_version)) return false;
    first_values(s);
    const u8* at = in + 1;
    s.chosen = static_cast<u8>(clamp(*at++, 0, key_count - 1));
    for (u32 i = 0; i < global_count; ++i) {
        const u32 p = key_params + i;
        const u8 byte = *at++;
        i32 value = limits[p].low < 0 ? static_cast<i8>(byte) : byte;
        if (old && p == p_swing) value = 50 - clamp(value, 0, 100) / 2;
        s.global[i] = static_cast<i16>(clamp(value, limits[p].low, limits[p].high));
    }
    for (u32 k = 0; k < key_count; ++k) {
        Key& key = s.keys[k];
        key.seed = 0;
        for (u32 b = 0; b < 4; ++b) key.seed |= static_cast<u32>(*at++) << (8 * b);
        if (old) {
            key.type = static_cast<u8>((at[0] & 15) + 1); key.density = static_cast<u8>((((at[0] >> 4) + 1) * 25 + 2) / 4);
            key.length = static_cast<u8>((at[1] & 15) + 1); key.range = static_cast<u8>(clamp(at[1] >> 4, 0, 4));
            const u32 edited = at[2] | static_cast<u32>(at[3]) << 8;
            at += 4;
            for (u32 i = 0; i < old_steps; ++i, at += 2)
                if (edited >> i & 1u) write_step(s, k, i, static_cast<u16>(at[0] | at[1] << 8));
            continue;
        }
        key.type = static_cast<u8>(clamp(at[0], 1, types_most)); key.density = static_cast<u8>(clamp(at[1], 0, 100));
        key.length = static_cast<u8>(clamp(at[2], 1, steps_most)); key.range = static_cast<u8>(clamp(at[3], 0, 4));
        at += 4;
    }
    if (old) return true;
    const u32 count = static_cast<u32>(clamp(at[0] | at[1] << 8, 0, edits_most));
    at += 2;
    for (u32 i = 0; i < count; ++i, at += 3) {
        const u32 word = at[0] | static_cast<u32>(at[1]) << 8 | static_cast<u32>(at[2]) << 16;
        if ((word & 31u) < key_count) write_step(s, word & 31u, word >> 5 & 63u, static_cast<u16>(word >> 11 & 1023u));
    }
    return true;
}
}
