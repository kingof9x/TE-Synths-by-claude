// acid_seq.cpp: "acid", a sequencer for the OP-1 Field (open-field level 5) that writes and plays 303-style
// bass lines. It is an original design: the generator and player are in seq_core.h, shared with the tests.
//
// What the owner meets:
//   `acid` at the end of the synth's list of sequencers (not the drum's). Chosen and switched on, it works the way
//   the unit's finger sequencer does: each of the 24 keys holds a pattern of its own.
//     - play mode "hold" (the first): hold a key and that key's pattern plays from its first step, at the next 16th
//       of the unit's clock; press another key while it plays and the line changes to that key's pattern (on the
//       next step, at the loop's end or from its first step, as "change" says); let go of it with the first key
//       still down and the first key's pattern comes back; let go of every key and it stops.
//     - play mode "latch": a key starts its pattern (or changes to it while another plays); shift and a key stops it.
//     - shift and a key in hold mode chooses that key for the knobs without playing it.
//     - the root is one note for every key (C to B, the "root" value) or, with root "key", the key held.
//   its page, the base's blank page painted by the pack, in place of the sequencer's screen: a map of the chosen
//     key's whole pattern along the top, up to 64 steps, the ones in the picture below it lighter; the pattern close
//     up as a row of roofs (height the pitch, width the gate, red an accent, a slope a slide, water a rest) that
//     goes past Clawd, who runs on the step playing; and the four values below. The loop's end is joined to its
//     start, where a dashed post stands. The header names the chosen key, and the key playing when it is another.
//   the knobs, only while its page is on the screen:
//     turn   the four values of the page shown; there are four pages of four (make, feel, play, keys). The four of
//            "make" (type, density, steps, octaves) are the chosen key's own; the rest are for every key
//     blue press    undo the last change (a knob's turn, a new pattern, a pattern brought back), up to five of them;
//                   with shift, a new pattern into every key
//     second press  the next page (with shift, the one before)
//     third press   the chosen key's previous pattern, up to five back; with shift, new notes and octaves only
//     red press     a new pattern into the chosen key: notes, octaves, accents and gates (but the locked parts); with
//                   shift, new rhythm only: gates and accents
//   everything kept in acid.bin, in a folder of its own the computer does not see: the knob values and the
//     24 keys' patterns (each is four seeds and four values, twenty bytes).
//
// The threads. `key` comes on whatever thread brings the key, `tick` on the sequencer thread, `run` on the key
// thread or a MIDI handler's, `input` on the key thread: none of them writes a line or touches a file. `key`
// takes every key (so it hears every key's up) and keeps which keys are held, the root and whether the pattern
// should be playing, inside op1f_mask sections. `tick` plays the notes. The frame function owns the knob values,
// makes the patterns and hands them to `tick` one key at a time, each inside an op1f_mask section; it also reads and writes the file and
// paints the page. No base helper is called inside a masked section.
//
// Nothing is divided, nothing of a runtime is called.

#include "build_r3_card.h"
#include "build_q_quiet.h"
#include "seq_core.h"
#include "clawd.h"

using namespace acidseq;

enum { KNOBS = 4, PAGES = 4, PRESS0 = 61, CLICK0 = 54, KNOB_BLUE = 0, KNOB_SECOND = 1, KNOB_THIRD = 2, KNOB_RED = 3 };
enum { FOLDER = 0, ASK = 0, SETTLE_MS = 1000, PERIOD_FRAMES = 256 };
enum { KEPT = 5 /* changes to undo, and patterns a key goes back to */, TURN_MS = 700 /* a rest this long ends a turn */ };
enum { FRAME_LEVEL_4 = 40, INPUT_LEVEL_2 = 36, TICK_LEVEL_5 = 32, KEY_LEVEL_5 = 32 };
enum { PLACES = 128, PLACE_OF_KEY = 53, SOURCES = 2, SYNTH = 0 };
enum { FILE_MAGIC = 0x51534341u /* "ACSQ" */, FILE_VERSION = 3, FILE_BEFORE = 2 /* density in 16ths, swing late only */, FILE_WORDS = 2 + PARAMS + 1 + KEYS * 5, FILE_BYTES = FILE_WORDS * 4 };

static const char LOG_FILE[] = "op1f/acid.cpp";
static const char SAVED[] = "acid.bin";

static const char PAGE_NAME[PAGES][6] = { "make", "feel", "play", "keys" };
static const char KEY_NAME[12][3] = { "f", "f#", "g", "g#", "a", "a#", "b", "c", "c#", "d", "d#", "e" };   // the keyboard begins at F
static const char ROOT_NAME[13][4] = { "key", "c", "c#", "d", "d#", "e", "f", "f#", "g", "g#", "a", "a#", "b" };
static const char CHANGE_NAME[3][6] = { "step", "bar", "start" };
static const char DIRECTION_NAME[4][5] = { "fwd", "back", "pend", "rand" };
static const char MODE_NAME[2][6] = { "hold", "latch" };
static const char RANGE_NAME[5][6] = { "0", "0/+1", "-1/+1", "0/+2", "-1/+2" };
static const char EVERY_NAME[6][4] = { "off", "1", "2", "4", "8", "16" };
static const u8 TURN_STEP[PARAMS] = { 1, 2, 1, 1, 2, 5, 1, 1, 1, 1, 1, 2, 1, 1, 1, 1 };   // per knob detent

extern "C" const Op1fCard op1f_card_clawd_acid_seq OP1F_NAMED("op1f_card_clawd_acid_seq");

// ---------------------------------------------------------------- shared between the threads

// What the frame function hands to `tick`, inside a section.
// `fresh` has a bit for each key whose pattern `tick` has not taken yet.
static struct { Pattern pattern[KEYS]; u32 fresh; i32 params[PARAMS]; u32 serial; } live;

// `key`'s, inside sections.
static struct {
    u8 held[SOURCES][PLACES];  // 1 a key held and playing, 2 a key held with shift (it only chooses)
    u8 note[SOURCES][PLACES];  // the note each held key came with
    u32 stamp[SOURCES][PLACES];   // when each was pressed, so that letting one go finds the one before
    u32 presses;
    u32 count;                 // playing keys held
    i32 asked;                 // the key whose pattern should play, 0 to 23
    i32 root;                  // that key's note
    u32 want;                  // the pattern should play
    u32 starts;                // a fresh start asked (counts)
    u32 stops, stops_seen;     // `run` counts its calls; `key` forgets the held keys when it sees a new count
} keys;

static volatile u32 mode_now;                         // hold or latch: written by the frame function only
static volatile u32 page_now;                         // the page shown: written by the frame function only
static volatile i32 turned[PAGES * KNOBS];            // the knobs' detents, by page: written by `input` only
static volatile u32 pressed[KNOBS], shifted[KNOBS];   // knob presses, and those with shift: written by `input` only
static volatile u32 auto_asks;                        // tick's asks for a new pattern
static volatile u32 auto_key;                         // the key tick asks the new pattern for
static volatile i32 playing_step = -1;                // the pattern step last played, for the page
static volatile i32 playing_key = -1;                 // the key whose pattern plays, for the page
static volatile u32 chosen_key;                       // the key the knobs and the page are on: the last one pressed
static volatile u32 notes_played, notes_refused, keys_heard;
static volatile u32 shown_how;

// `tick`'s own.
static Player player;
static Pattern tick_bank[KEYS];
static i32 tick_params[PARAMS];
static u32 tick_serial = 0xffffffffu, tick_starts, tick_stops;
static u32 tick_ready;

// ---------------------------------------------------------------- the sequencer's calls

static bool send_on(void*, u32 note, u32 velocity) {
    if (velocity < 1) velocity = 1;
    if (velocity > 127) velocity = 127;
    if (op1f_note_on(&op1f_card_clawd_acid_seq, note, velocity, 0)) { ++notes_played; return true; }
    ++notes_refused;
    return false;
}

static void send_off(void*, u32 note) {
    op1f_note_off(&op1f_card_clawd_acid_seq, note, 0);
}

static const Out OUT = { 0, send_on, send_off };

// A pattern copied step by step (a struct copy could become a call of memcpy, which a pack cannot link): only the
// steps of its loop, as those past it are never played and this runs inside a masked section.
static void copy(Pattern& to, const Pattern& from) {
    to.length = from.length;
    for (u32 i = 0; i < (u32)from.length; ++i) {
        to.step[i].degree = from.step[i].degree; to.step[i].octave = from.step[i].octave;
        to.step[i].accent = from.step[i].accent; to.step[i].gate = from.step[i].gate;
    }
}

extern "C" int acid_key(const Op1fKey* e) OP1F_NAMED("acid_key");
extern "C" int acid_key(const Op1fKey* e) {
    if (e->bytes < (u32)KEY_LEVEL_5 || e->host != (u32)SYNTH || e->note > 127u) return 0;
    u32 down = e->what == (u32)OP1F_DOWN ? 1u : 0u;
    if (!down && e->what != (u32)OP1F_UP) return 0;
    int place = e->key + PLACE_OF_KEY;
    int index = e->key;                                 // the pattern's key: a MIDI note past the keyboard wraps onto it
    if (place < 0 || place >= (int)PLACES) return 0;
    while (index < 0) index += KEYS;
    while (index >= (int)KEYS) index -= KEYS;
    u32 source = e->from == (u32)OP1F_FROM_MIDI ? 1u : 0u;
    u32 latch = mode_now == (u32)MODE_LATCH;
    u32 was = op1f_mask();
    if (keys.stops_seen != keys.stops) {                // switched off and on since: the keys held before forgotten
        keys.stops_seen = keys.stops;
        for (u32 i = 0; i < (u32)PLACES; ++i) { keys.held[0][i] = 0; keys.held[1][i] = 0; }
        keys.count = 0;
    }
    u8* held = &keys.held[source][place];
    u32 fell_back = 0;
    if (down) {
        if (*held == 1) --keys.count;
        if (e->shift) {
            *held = 2;                                     // shift and a key: it is chosen for the knobs, not played
            if (latch) keys.want = 0;                      // and in latch mode the line stops
        } else {
            *held = 1;
            ++keys.count;
            keys.note[source][place] = (u8)e->note;
            keys.stamp[source][place] = ++keys.presses;
            keys.asked = index;
            keys.root = (i32)e->note;
            if (!keys.want) { keys.want = 1; ++keys.starts; }
        }
    } else if (*held) {
        u32 played = *held == 1;
        *held = 0;
        if (played) {
            --keys.count;
            if (!latch && keys.count == 0) keys.want = 0;
            else if (!latch) {                             // back to the key pressed last of those still held
                u32 best = 0;
                int found = -1, from = 0;
                for (u32 so = 0; so < (u32)SOURCES; ++so)
                    for (int i = 0; i < (int)PLACES; ++i)
                        if (keys.held[so][i] == 1 && keys.presses - keys.stamp[so][i] <= keys.presses - best) {
                            best = keys.stamp[so][i]; found = i; from = (int)so;
                        }
                if (found >= 0) {
                    int back = found - PLACE_OF_KEY;
                    while (back < 0) back += KEYS;
                    while (back >= (int)KEYS) back -= KEYS;
                    keys.asked = back;
                    keys.root = (i32)keys.note[from][found];
                    fell_back = 1;
                }
            }
        }
    }
    i32 now_asked = keys.asked;
    op1f_unmask(was);
    if (down) { ++keys_heard; chosen_key = (u32)(e->shift ? index : now_asked); }
    else if (fell_back) chosen_key = (u32)now_asked;
    return 1;
}

extern "C" void acid_run(unsigned host, unsigned how) OP1F_NAMED("acid_run");
extern "C" void acid_run(unsigned host, unsigned how) {
    (void)how;
    if (host != (u32)SYNTH) return;
    u32 was = op1f_mask();
    keys.want = 0;
    ++keys.stops;
    op1f_unmask(was);
}

extern "C" void acid_tick(const Op1fTick* now) OP1F_NAMED("acid_tick");
extern "C" void acid_tick(const Op1fTick* now) {
    if (now->bytes < (u32)TICK_LEVEL_5 || now->host != (u32)SYNTH) return;
    if (!tick_ready) { reset(player); tick_ready = 1; }
    for (u32 k = 0; live.fresh != 0u && k < (u32)KEYS; ++k) {   // the patterns made since, a key to a section
        u32 was = op1f_mask();
        if (live.fresh & (1u << k)) { copy(tick_bank[k], live.pattern[k]); live.fresh &= ~(1u << k); }
        op1f_unmask(was);
    }
    u32 was = op1f_mask();
    if (live.serial != tick_serial) {
        tick_serial = live.serial;
        for (u32 i = 0; i < (u32)PARAMS; ++i) tick_params[i] = live.params[i];
    }
    i32 held = keys.root, asked = keys.asked;
    u32 want = keys.want, starts = keys.starts, stops = keys.stops;
    op1f_unmask(was);
    if (stops != tick_stops) {                          // a STOP: the base has ended our notes
        tick_stops = stops;
        player.sounding = -1;
        player.off_at = NEVER;
        player.running = 0;
    }
    if (tick_serial == 0xffffffffu) return;             // no pattern yet (the first frame has not come)
    if (!want) {
        if (player.running) stop(player, OUT);
        playing_step = -1;
        playing_key = -1;
        return;
    }
    if (!player.running || starts != tick_starts || now->jumped) {
        tick_starts = starts;
        silence(player, OUT);
        start(player, now->count, now->pulse);
    }
    if (tick(player, tick_bank, asked, tick_params, root_note(tick_params[ROOT], held), now->count, OUT) & WANT_GENERATE) {
        auto_key = (u32)player.key;
        auto_asks = auto_asks + 1u;
    }
    playing_step = player.shown;
    playing_key = player.key;
}

extern "C" void acid_shown(unsigned where, unsigned how) OP1F_NAMED("acid_shown");
extern "C" void acid_shown(unsigned where, unsigned how) {
    (void)where;
    shown_how = how;
}

// ---------------------------------------------------------------- the knobs

extern "C" int acid_input(const Op1fInput* e) OP1F_NAMED("acid_input");
extern "C" int acid_input(const Op1fInput* e) {
    if (e->bytes < (u32)INPUT_LEVEL_2 || !e->mine) return 0;
    if (e->what == (u32)OP1F_TURN) {
        if (e->key >= (u32)KNOBS) return 0;
        u32 at = (page_now & (PAGES - 1)) * KNOBS + e->key;
        turned[at] = turned[at] + (e->turn >> 10);       // 1024 a detent
        return 1;
    }
    if (e->key >= (u32)PRESS0 && e->key < (u32)(PRESS0 + KNOBS)) {
        if (e->what == (u32)OP1F_DOWN || e->what == (u32)OP1F_DOWN_SHIFT) {
            u32 k = e->key - PRESS0;
            const bool shift = e->what == (u32)OP1F_DOWN_SHIFT || e->shift;
            if (shift) shifted[k] = shifted[k] + 1u;
            else pressed[k] = pressed[k] + 1u;
        }
        return 1;
    }
    if (e->key >= (u32)CLICK0 && e->key < (u32)(CLICK0 + KNOBS)) return 1;   // the click that follows a press
    return 0;
}

// ---------------------------------------------------------------- the frame function's work

// What undo goes back to: every value and every key, as they were before a change.
struct Moment { i32 params[PARAMS]; KeyPattern bank[KEYS]; };
// The patterns a key had before the one it has, the newest last.
struct Before { KeyPattern was[KEPT]; u32 count; };

static struct {
    u32 started, stood, refusal_said;
    i32 params[PARAMS];
    KeyPattern bank[KEYS];
    Pattern patterns[KEYS];
    u32 chosen, stale, params_dirty;
    i32 seen_turned[PAGES * KNOBS];
    u32 seen_pressed[KNOBS], seen_shifted[KNOBS], seen_auto;
    Moment undo[KEPT];
    u32 undo_count, turning, turned_at;   // turning: the knob under way (its place + 1): its whole turn is one change
    Before before[KEYS];
    u32 page, serial, entropy, generated;
    u32 changed_at, unsaved, writes, failed;
    u32 file[FILE_WORDS];
    char text[16];
    u32 printed[4];
    int countdown;
    QuietGate quiet;
} state;

static u32 put(char* out, u32 at, u32 room, const char* text) {
    while (*text && at + 1 < room) out[at++] = *text++;
    out[at] = 0;
    return at;
}

static u32 put_number(char* out, u32 at, u32 room, i32 v) {
    if (v < 0) { if (at + 1 < room) out[at++] = '-'; v = -v; }
    u32 n = (u32)v;
    char digits[12];
    u32 k = 0;
    do {
        u32 tens = 0;
        while (n >= 10u) { n -= 10u; ++tens; }
        digits[k++] = (char)('0' + n);
        n = tens;
    } while (n != 0u && k < sizeof digits);
    while (k > 0 && at + 1 < room) out[at++] = digits[--k];
    out[at] = 0;
    return at;
}

// A value as the page shows it.
static void value_text(char* out, u32 room, u32 which, i32 v) {
    out[0] = 0;
    switch (which) {
    case SCALE: put(out, 0, room, SCALE_LIST[v].name); return;
    case DIRECTION: put(out, 0, room, DIRECTION_NAME[v]); return;
    case MODE: put(out, 0, room, MODE_NAME[v]); return;
    case RANGE: put(out, 0, room, RANGE_NAME[v]); return;
    case EVERY: put(out, 0, room, EVERY_NAME[v]); return;
    case ROOT: put(out, 0, room, ROOT_NAME[v]); return;
    case CHANGE: put(out, 0, room, CHANGE_NAME[v]); return;
    case LOCK: {
        static const char LETTER[4] = { 'n', 'a', 'g', 'o' };    // notes, accents, gates, octaves
        for (u32 i = 0; i < 4; ++i) out[i] = (v >> i) & 1 ? LETTER[i] : '-';
        out[4] = 0;
        return;
    }
    case TYPE: { const u32 at = put_number(out, 0, room, v); put(out, put(out, at, room, " "), room, TYPE_NAME[(v - 1) >> FAMILY_BITS]); return; }
    case DENSITY: put(out, put_number(out, 0, room, v), room, "%"); return;
    case TRANSPOSE: if (v > 0) { put_number(out, put(out, 0, room, "+"), room, v); return; } break;
    default: break;
    }
    put_number(out, 0, room, v);
}

static void defaults() {
    for (u32 i = 0; i < (u32)PARAMS; ++i) state.params[i] = LIMITS[i].first;
    for (u32 k = 0; k < (u32)KEYS; ++k) first_key(state.bank[k], k);
    state.chosen = 0;
}

// The chosen key's own four values, onto the knobs of "make".
static void show_key() {
    const KeyPattern& k = state.bank[state.chosen];
    state.params[TYPE] = k.type; state.params[DENSITY] = k.density;
    state.params[LENGTH] = k.length; state.params[RANGE] = k.range;
}

static void load() {
    int got = op1f_read(&op1f_card_clawd_acid_seq, FOLDER, SAVED, state.file, sizeof state.file);
    if (got < 0) {
        op1f_log(3, LOG_FILE, 2, "acid: no acid.bin read at the start (answer %d): the first settings", got);
        return;
    }
    if (got != (int)FILE_BYTES || state.file[0] != (u32)FILE_MAGIC || (state.file[1] != (u32)FILE_VERSION && state.file[1] != (u32)FILE_BEFORE)) {
        op1f_log(2, LOG_FILE, 3, "acid: acid.bin of %u bytes is not this pack's settings: the first settings", (u32)got);
        return;
    }
    const bool before = state.file[1] == (u32)FILE_BEFORE;   // the patterns and settings of the version before carry over
    for (u32 i = 0; i < (u32)PARAMS; ++i) {
        i32 v = (i32)state.file[2 + i];
        if (before && i == (u32)SWING) v = 50 - (clamp(v, 0, 100) >> 1);      // 0 to 100 late is 50 down to 0
        state.params[i] = clamp(v, LIMITS[i].low, LIMITS[i].high);
    }
    state.chosen = state.file[2 + PARAMS] < (u32)KEYS ? state.file[2 + PARAMS] : 0u;
    const u32* w = &state.file[2 + PARAMS + 1];
    for (u32 k = 0; k < (u32)KEYS; ++k, w += 5) {
        KeyPattern& key = state.bank[k];
        key.seeds.notes = w[0]; key.seeds.accents = w[1]; key.seeds.gates = w[2]; key.seeds.octaves = w[3];
        key.type = (u8)clamp((i32)(w[4] & 255u), LIMITS[TYPE].low, LIMITS[TYPE].high);
        i32 density = (i32)((w[4] >> 8) & 255u);
        if (before) density = (density * 25 + 2) >> 2;        // 16ths to hundredths
        key.density = (u8)clamp(density, LIMITS[DENSITY].low, LIMITS[DENSITY].high);
        key.length = (u8)clamp((i32)((w[4] >> 16) & 255u), LIMITS[LENGTH].low, LIMITS[LENGTH].high);
        key.range = (u8)clamp((i32)(w[4] >> 24), LIMITS[RANGE].low, LIMITS[RANGE].high);
    }
    op1f_log(3, LOG_FILE, 4, "acid: acid.bin read at the start, key %u", state.chosen);
}

static void save() {
    state.file[0] = (u32)FILE_MAGIC;
    state.file[1] = (u32)FILE_VERSION;
    for (u32 i = 0; i < (u32)PARAMS; ++i) state.file[2 + i] = (u32)state.params[i];
    state.file[2 + PARAMS] = state.chosen;
    u32* w = &state.file[2 + PARAMS + 1];
    for (u32 k = 0; k < (u32)KEYS; ++k, w += 5) {
        const KeyPattern& key = state.bank[k];
        w[0] = key.seeds.notes; w[1] = key.seeds.accents; w[2] = key.seeds.gates; w[3] = key.seeds.octaves;
        w[4] = (u32)key.type | (u32)key.density << 8 | (u32)key.length << 16 | (u32)key.range << 24;
    }
    state.unsaved = 0;
    int answer = op1f_write(&op1f_card_clawd_acid_seq, FOLDER, SAVED, state.file, FILE_BYTES);
    if (answer == (int)FILE_BYTES) ++state.writes;
    else {
        ++state.failed;                                   // tried again at the next change (unsaved stays 0:
                                                          // retrying every frame would flood the log and the disk)
        op1f_log(2, LOG_FILE, 5, "acid: acid.bin could not be written (answer %d)", answer);
    }
}

// The patterns of the keys that changed are made again and handed to `tick`, each in a section of its own; then
// the values, when one of them changed.
static void publish() {
    for (u32 k = 0; state.stale != 0u && k < (u32)KEYS; ++k) {
        if (!(state.stale & (1u << k))) continue;
        state.stale &= ~(1u << k);
        build(state.patterns[k], state.bank[k]);
        u32 was = op1f_mask();
        copy(live.pattern[k], state.patterns[k]);
        live.fresh |= 1u << k;
        op1f_unmask(was);
    }
    if (!state.params_dirty) return;
    state.params_dirty = 0;
    ++state.serial;
    if (state.serial == 0xffffffffu) state.serial = 0;
    u32 was = op1f_mask();
    for (u32 i = 0; i < (u32)PARAMS; ++i) live.params[i] = state.params[i];
    live.serial = state.serial;
    if (state.params[MODE] == MODE_HOLD && keys.count == 0) keys.want = 0;   // back to hold with no key down: stop
    op1f_unmask(was);
    mode_now = (u32)state.params[MODE];
}

// Copied field by field, as `copy` above and for its reason.
static void put_key(KeyPattern& to, const KeyPattern& from) {
    to.seeds.notes = from.seeds.notes; to.seeds.accents = from.seeds.accents;
    to.seeds.gates = from.seeds.gates; to.seeds.octaves = from.seeds.octaves;
    to.type = from.type; to.density = from.density; to.length = from.length; to.range = from.range;
}

static void put_moment(Moment& to, const Moment& from) {
    for (u32 i = 0; i < (u32)PARAMS; ++i) to.params[i] = from.params[i];
    for (u32 k = 0; k < (u32)KEYS; ++k) put_key(to.bank[k], from.bank[k]);
}

// Before a change: what there is now goes on the undo pile, the oldest of five off it.
static void remember() {
    if (state.undo_count == (u32)KEPT) {
        for (u32 i = 0; i + 1u < (u32)KEPT; ++i) put_moment(state.undo[i], state.undo[i + 1u]);
        --state.undo_count;
    }
    Moment& now = state.undo[state.undo_count++];
    for (u32 i = 0; i < (u32)PARAMS; ++i) now.params[i] = state.params[i];
    for (u32 k = 0; k < (u32)KEYS; ++k) put_key(now.bank[k], state.bank[k]);
}

static bool same_key(const KeyPattern& a, const KeyPattern& b) {
    return a.seeds.notes == b.seeds.notes && a.seeds.accents == b.seeds.accents && a.seeds.gates == b.seeds.gates &&
           a.seeds.octaves == b.seeds.octaves && a.type == b.type && a.density == b.density && a.length == b.length &&
           a.range == b.range;
}

// The last change taken back. The knobs stay on the key chosen now.
static bool undo() {
    if (!state.undo_count) return false;
    const Moment& was = state.undo[--state.undo_count];
    for (u32 i = 0; i < (u32)PARAMS; ++i) state.params[i] = was.params[i];
    for (u32 k = 0; k < (u32)KEYS; ++k) {
        if (same_key(state.bank[k], was.bank[k])) continue;
        put_key(state.bank[k], was.bank[k]);
        state.stale |= 1u << k;
    }
    show_key();
    state.params_dirty = 1;
    return true;
}

// The pattern the chosen key had before the one it has.
static bool previous_pattern() {
    Before& b = state.before[state.chosen];
    if (!b.count) return false;
    remember();
    put_key(state.bank[state.chosen], b.was[--b.count]);
    show_key();
    state.stale |= 1u << state.chosen;
    return true;
}

// New seeds for a key's parts that are not locked. The pattern it had is kept, to go back to.
static void generate(u32 key, u32 parts, u32 ms) {
    if (key >= (u32)KEYS) return;
    Before& b = state.before[key];
    if (b.count == (u32)KEPT) {
        for (u32 i = 0; i + 1u < (u32)KEPT; ++i) put_key(b.was[i], b.was[i + 1u]);
        --b.count;
    }
    put_key(b.was[b.count++], state.bank[key]);
    state.entropy = mix(state.entropy + ms + 0x51ed27u + key * 0x9e3779b9u);
    reseed(state.bank[key].seeds, parts & ~(u32)state.params[LOCK], state.entropy);
    ++state.generated;
    state.stale |= 1u << key;
}

// ---------------------------------------------------------------- painting

enum { HOME_X = 170, STEP_PITCH = 38, BEFORE = 5, AFTER = 8, BACK = 4, AHEAD = 6, LOWEST_Y = 141, SPREAD = 36, WATER_Y = 150, HOP_MS = 120 };
enum { MAP_X = 16, MAP_Y = 44, MAP_WIDE = 448, MAP_HIGH = 24, BIG = 3 };

// Clawd's run along the steps, and the step at HOME_X, which the picture is moved to follow.
static struct { i32 step, base; int from_y, across, moved, slid, travel; u32 at, long_ms; } runner = {-1, 0, 0, 0, 0, 0, 0, 0, 0};

// From step `from` to step `to` of a loop the shorter way round, forwards if both are as short.
static int around(i32 to, i32 from, i32 length) {
    int d = (int)(to - from);
    while (d * 2 > (int)length) d -= (int)length;
    while (d * 2 <= -(int)length) d += (int)length;
    return d;
}

struct Skyline {                                               // blocks of flats, drifting, some windows lit
    int drift;
    int operator()(int x, int y) const {
        const int u = x + drift, block = u >> 5, across = u & 31;
        if (across < 6 || y < 76 || y <= 128 - ((clawd::scatter((u32)block, 21) * 9) >> 8) * 8) return 0;
        return clawd::scatter((u32)(block * 9 + (across >> 3)), (u32)y) < 31 ? 154 : 102;
    }
};

// Where Clawd stands on a step: on its roof, or on the water of a rest.
static int roof(const Step& s, int note, int low, int each) {
    return s.gate == GATE_REST ? (int)WATER_Y : LOWEST_Y - (((note - low) * each) >> 8);
}
// How wide a step is painted that has `room`: by its gate and the gate knob.
static int gate_wide(u32 gate, int room) {
    static const int PART[5] = { 0, 82, 146, 201, 256 };                           // of 256
    if (gate == GATE_SLIDE) return room;
    return clawd::clamp((((room * PART[gate]) >> 8) * state.params[GATE] * 41) >> 12, 2, room > 3 ? room - 1 : 2);
}
// A box that may begin left of the screen or end right of it.
static void across(void* canvas, int x, int y, int wide, int high, unsigned colour) {
    if (x < 0) { wide += x; x = 0; }
    if (x + wide > 480) wide = 480 - x;
    if (wide > 0) op1f_paint_box(canvas, x, y, wide, high, colour);
}
static void put_key(screen::Text& to, u32 key) {
    to.put(KEY_NAME[key < 12u ? key : key - 12u]).put(key < 12u ? "1" : "2");
}

static void paint(void* canvas, u32 ms, u32 how) {
    using clawd::DIM;
    using clawd::GREY;
    using clawd::MID;
    const unsigned NIGHT = OP1F_COLOUR(0x10, 0x12, 0x14);
    // Stars, and the skyline behind.
    static const unsigned STARS[clawd::Field::COLOURS] = {DIM, DIM, DIM, DIM, DIM, DIM};
    clawd::field.clear();
    for (u32 i = 0; i < 46u; ++i)
        clawd::field.put((clawd::scatter(i, 11) * 78) >> 8, (clawd::scatter(i, 12) * 8) >> 8,
                         clawd::scatter(i, (ms >> 10) + i) < 51 ? '+' : '.', 0);
    clawd::field.paint(canvas, 6, 72, STARS);
    Skyline skyline = {(int)((ms & 0x3ffffffu) >> 9) + (runner.travel >> 3)};
    clawd::halftone(canvas, 44, 156, skyline);
    for (u32 p = 0; p < (u32)PAGES; ++p) {
        const int middle = 66 + 116 * (int)p;
        clawd::centred(canvas, middle, 28, PAGE_NAME[p], p == state.page ? clawd::WHITE : DIM, 1);
        if (p == state.page) op1f_paint_box(canvas, middle - 14, 38, 28, 2, clawd::ORANGE);
    }

    const Pattern& pattern = state.patterns[state.chosen];
    const i32 sounding_key = playing_key, length = pattern.length;
    i32 playing = sounding_key == (i32)state.chosen ? playing_step : -1;         // Clawd runs on the key playing only
    if (playing >= length) playing = -1;                                          // the loop was just made shorter
    const u32 scale = (u32)state.params[SCALE];
    int note[STEPS], low = 999, high = -999;
    for (i32 i = 0; i < length; ++i) {
        const Step& s = pattern.step[i];
        note[i] = semitones(s.degree, scale) + 12 * s.octave;
        if (s.gate == GATE_REST) continue;
        if (note[i] < low) low = note[i];
        if (note[i] > high) high = note[i];
    }
    const u32 range = (u32)(high - low < 12 ? 12 : high - low);                   // an octave at least
    const int each = (int)clawd::udiv(SPREAD << 8, range), each_small = (int)clawd::udiv((MAP_HIGH - 10) << 8, range);

    // Which step stands at HOME_X. A step beside the last one moves the picture on; in "rand" Clawd leaps about the
    // steps in sight instead, and only a leap out of sight moves the picture.
    const i32 at = playing >= 0 ? playing : 0;
    if (runner.base >= length) runner.base = 0;
    int stand = around(at, runner.base, length);                                   // Clawd's place from HOME_X, in steps
    if (at != runner.step) {
        const i32 was = runner.step;
        const int stood = was >= 0 && was < length ? around(was, runner.base, length) : 0;
        const bool in_sight = playing >= 0 && was >= 0 && was < length && stand >= -BACK && stand <= AHEAD;
        const u32 gap = ms - runner.at;
        runner.long_ms = gap < 2u * HOP_MS ? gap >> 1 : (u32)HOP_MS;
        runner.from_y = in_sight ? roof(pattern.step[was], note[was], low, each) : roof(pattern.step[at], note[at], low, each) - 26;
        runner.slid = in_sight && pattern.step[was].gate == GATE_SLIDE;
        runner.moved = 0;
        runner.across = 0;
        if (in_sight && state.params[DIRECTION] == DIR_RANDOM) runner.across = (stood - stand) * STEP_PITCH;
        else {
            if (in_sight) { runner.moved = stand * STEP_PITCH; runner.across = stood * STEP_PITCH; runner.travel += runner.moved; }
            runner.base = at;
            stand = 0;
        }
        runner.step = at;
        runner.at = ms;
    }
    const u32 since = ms - runner.at;
    const bool hop = since < runner.long_ms;
    const int part = hop ? (int)clawd::udiv(since << 8, runner.long_ms) : 256;
    const int slip = (runner.moved * (256 - part)) >> 8;                            // the picture still has so far to go

    // The map: the whole loop, the steps in the picture lighter, a post every 16 steps, and Clawd's place.
    op1f_paint_box(canvas, MAP_X - 2, MAP_Y, MAP_WIDE + 4, MAP_HIGH, NIGHT);
    int pitch = (int)clawd::udiv(MAP_WIDE << 8, (u32)length);
    if (pitch > 28 << 8) pitch = 28 << 8;
    for (i32 i = 0; i < length; ++i) {
        const Step& s = pattern.step[i];
        const int x = MAP_X + ((i * pitch) >> 8), wide = (((i + 1) * pitch) >> 8) - ((i * pitch) >> 8);
        if (i && !(i & 15)) op1f_paint_box(canvas, x - 1, MAP_Y + 2, 1, MAP_HIGH - 4, DIM);
        if (i == at) op1f_paint_box(canvas, x, MAP_Y + MAP_HIGH - 2, wide - 1, 2, clawd::ORANGE);
        if (s.gate == GATE_REST) continue;
        const int off = around(i, runner.base, length);
        op1f_paint_box(canvas, x, MAP_Y + MAP_HIGH - 7 - (((note[i] - low) * each_small) >> 8), gate_wide(s.gate, wide), 2,
                       s.accent && state.params[ACCENT] > 0 ? clawd::RED : off >= -BACK && off <= AHEAD ? clawd::WHITE : MID);
    }

    // The steps, close up, going past.
    for (int k = -BEFORE; k <= AFTER; ++k) {
        i32 i = runner.base + k;
        while (i < 0) i += length;
        while (i >= length) i -= length;
        const Step& s = pattern.step[i];
        const int x = HOME_X + k * STEP_PITCH + slip, y = roof(s, note[i], low, each);
        if (x <= -STEP_PITCH || x >= 480) continue;
        if (i == 0 && x >= 6)
            for (int post = 74; post < 156; post += 6) op1f_paint_box(canvas, x - 5, post, 1, 3, MID);
        if (s.gate == GATE_REST) {
            if (x >= 0) op1f_paint_text(canvas, x + 7, 147, (ms >> 8) & 1u ? "~-~" : "-~-", clawd::BLUE, 1);
            continue;
        }
        const int wide = s.gate == GATE_SLIDE ? STEP_PITCH : clawd::clamp(gate_wide(s.gate, STEP_PITCH), 10, STEP_PITCH);
        const unsigned c = s.accent && state.params[ACCENT] > 0 ? clawd::RED : i == playing && k == stand ? clawd::WHITE : GREY;
        across(canvas, x, y, wide, 7, c);
        for (int leg = y + 10; leg < WATER_Y; leg += 8) {
            across(canvas, x + 4, leg, 2, 4, MID);
            if (wide > 16) across(canvas, x + 14, leg, 2, 4, MID);
        }
        const i32 next = i + 1 < length ? i + 1 : 0;
        if (s.gate == GATE_SLIDE && x >= 0 && x + STEP_PITCH + 2 < 480 && pattern.step[next].gate != GATE_REST)
            op1f_paint_line(canvas, x + STEP_PITCH - 6, y + 3, x + STEP_PITCH + 2, roof(pattern.step[next], note[next], low, each) + 3, 4, c);
    }
    op1f_paint_box(canvas, MAP_X, 157, MAP_WIDE, 2, clawd::FAINT);

    // Clawd: a hop to each step as it plays, along the slope after a slide; at rest it waits on the first step.
    const Step& on = pattern.step[at];
    const bool wet = on.gate == GATE_REST;
    int x = HOME_X + 1 + stand * STEP_PITCH, y = roof(on, note[at], low, each);
    clawd::Pose pose;
    if (hop) {                                                    // up slowing, down speeding
        const int fall = runner.slid ? part : clawd::speeding(part);
        x += (runner.across * (256 - part)) >> 8;
        y = runner.from_y + (((y - runner.from_y) * (y < runner.from_y ? clawd::slowing(part) : fall)) >> 8);
        if (!runner.slid) {
            y -= part < 110 ? (10 * clawd::slowing((part * 596) >> 8)) >> 8 : (10 * (256 - clawd::speeding(((part - 110) * 449) >> 8))) >> 8;
            pose.left = pose.right = 2;
            pose.lift = 1;
        }
    } else if (playing >= 0 && since < runner.long_ms + 50u) pose.lift = -2;   // the landing gives
    if (playing < 0) clawd::idle(pose, since, BIG);
    else pose.legs = hop ? (int)clawd::STAND : clawd::spin(ms, clawd::WALK);
    pose.eyes = playing >= 0 && on.accent && !wet && since < 160u ? clawd::HAPPY : clawd::blink(ms) ? clawd::SHUT : clawd::OPEN;
    clawd::body(canvas, x, y - 10 * BIG + (!hop && wet ? 6 : 0), BIG, pose);
    if (hop && runner.slid) op1f_paint_text(canvas, x - 28, y - 10, "---", clawd::LIGHT_OCHRE, 1);

    screen::Text tag;
    put_key(tag.put("key "), state.chosen);
    if (sounding_key >= 0 && sounding_key != (i32)state.chosen) put_key(tag.put("  plays "), (u32)sounding_key);
    else tag.put("  ").put(MODE_NAME[state.params[MODE] ? 1 : 0]);
    clawd::header(canvas, "clawd acid seq", tag.s, false, (how & (u32)OP1F_SHOWN_OFF) != 0);
    for (u32 k = 0; k < (u32)KNOBS; ++k) {
        const u32 which = state.page * KNOBS + k;
        const Limits& l = LIMITS[which];
        value_text(state.text, sizeof state.text, which, state.params[which]);
        clawd::slot(canvas, k, l.name, (int)clawd::udiv((u32)(state.params[which] - l.low) << 10, (u32)(l.high - l.low)), state.text);
    }
}

static void say_period() {
    u32 now[4] = { keys_heard, notes_played, notes_refused, state.generated };
    op1f_log(3, LOG_FILE, 1, "acid: %u key(s), %u note(s) played, %u refused, %u generation(s); key %u, %u write(s), %u failed",
             now[0] - state.printed[0], now[1] - state.printed[1], now[2] - state.printed[2], now[3] - state.printed[3],
             state.chosen, state.writes, state.failed);
    for (u32 i = 0; i < 4; ++i) state.printed[i] = now[i];
}

extern "C" void acid_frame(const Op1fFrame* now) OP1F_NAMED("acid_frame");
extern "C" void acid_frame(const Op1fFrame* now) {
    if (now->bytes < (u32)FRAME_LEVEL_4) return;
    if (!state.started) {
        state.started = 1;
        defaults();
        load();
        for (u32 i = 0; i < (u32)(PAGES * KNOBS); ++i) state.seen_turned[i] = turned[i];
        for (u32 k = 0; k < (u32)KNOBS; ++k) { state.seen_pressed[k] = pressed[k]; state.seen_shifted[k] = shifted[k]; }
        state.seen_auto = auto_asks;
        state.entropy = mix(now->ms ^ 0xacacu);
        state.stale = (1u << KEYS) - 1u;
        state.params_dirty = 1;
        chosen_key = state.chosen;
        show_key();
    }
    if (!state.stood) {
        if (op1f_page_stand_in(&op1f_card_clawd_acid_seq, ASK, 0)) {
            state.stood = 1;
            op1f_log(3, LOG_FILE, 6, "acid: its page stands in for the sequencer's screen");
        } else if (!state.refusal_said) {
            state.refusal_said = 1;
            op1f_log(2, LOG_FILE, 7, "acid: the base did not take its page");
        }
    }
    u32 changed = 0;
    const u32 chosen = chosen_key;                       // the key pressed last: the knobs of "make" go to it
    if (chosen < (u32)KEYS && chosen != state.chosen) {
        state.chosen = chosen;
        show_key();
        state.turning = 0;
    }
    if (state.turning && now->ms - state.turned_at >= (u32)TURN_MS) state.turning = 0;
    for (u32 i = 0; i < (u32)(PAGES * KNOBS); ++i) {     // the knobs, as far as the limits let them
        i32 t = turned[i], d = t - state.seen_turned[i];
        state.seen_turned[i] = t;
        if (!d) continue;
        i32 v = clamp(state.params[i] + d * (i32)TURN_STEP[i], LIMITS[i].low, LIMITS[i].high);
        if (v == state.params[i]) continue;
        if (state.turning != i + 1u) { remember(); state.turning = i + 1u; }   // the whole turn is one change
        state.turned_at = now->ms;
        state.params[i] = v;
        changed = 1;
        if (i < (u32)KEY_PARAMS) {                       // one of the chosen key's own
            KeyPattern& k = state.bank[state.chosen];
            k.type = (u8)state.params[TYPE]; k.density = (u8)state.params[DENSITY];
            k.length = (u8)state.params[LENGTH]; k.range = (u8)state.params[RANGE];
            state.stale |= 1u << state.chosen;
        } else state.params_dirty = 1;
    }
    for (u32 k = 0; k < (u32)KNOBS; ++k) {
        const u32 p = pressed[k];
        if (p == state.seen_pressed[k]) continue;
        state.seen_pressed[k] = p;
        state.turning = 0;
        if (k == (u32)KNOB_BLUE) { if (undo()) changed = 1; }
        else if (k == (u32)KNOB_SECOND) state.page = (state.page + 1u) & (PAGES - 1);
        else if (k == (u32)KNOB_THIRD) { if (previous_pattern()) changed = 1; }
        else { remember(); generate(state.chosen, 15u, now->ms); changed = 1; }
    }
    for (u32 k = 0; k < (u32)KNOBS; ++k) {               // the same with shift
        const u32 p = shifted[k];
        if (p == state.seen_shifted[k]) continue;
        state.seen_shifted[k] = p;
        state.turning = 0;
        if (k == (u32)KNOB_SECOND) { state.page = (state.page + PAGES - 1u) & (PAGES - 1); continue; }
        remember();
        if (k == (u32)KNOB_BLUE) for (u32 key = 0; key < (u32)KEYS; ++key) generate(key, 15u, now->ms);
        else generate(state.chosen, k == (u32)KNOB_THIRD ? LOCK_NOTES | LOCK_OCTAVES : LOCK_GATES | LOCK_ACCENTS, now->ms);
        changed = 1;
    }
    page_now = state.page;
    if (auto_asks != state.seen_auto) {
        state.seen_auto = auto_asks;
        generate(auto_key, 15u, now->ms);
    }
    if (changed) { state.changed_at = now->ms; state.unsaved = 1; }
    publish();
    u32 on_page = now->page == &op1f_card_clawd_acid_seq ? 1u : 0u;
    if (state.unsaved && !now->disk && (now->ms - state.changed_at >= (u32)SETTLE_MS || !on_page)) save();
    if (on_page && now->canvas != 0) paint(now->canvas, now->ms, shown_how);
    u32 moved = (keys_heard ^ state.printed[0]) | (notes_played ^ state.printed[1]) | (notes_refused ^ state.printed[2])
              | (state.generated ^ state.printed[3]);
    if (quiet_popup(&state.quiet, now->popup != 0) && moved) say_period();
    if (--state.countdown > 0) return;
    state.countdown = PERIOD_FRAMES;
    u32 sign = quiet_mix(quiet_mix(quiet_start(), keys_heard), notes_played);
    sign = quiet_mix(quiet_mix(sign, notes_refused), state.generated);
    if (quiet_period(&state.quiet, sign, moved != 0) && moved) say_period();
}
