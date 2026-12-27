// SPDX-License-Identifier: MIT
// timestretch: a drum engine that sounds, for open-field on the OP-1 Field (OS 1.7.3, base 65 or later).
// It names no address of the unit's and changes no place of the firmware: it only uses the base's API
// (open-field docs/drum-engine.md "A drum engine that sounds", docs/sample.md, docs/more-values.md).
//
// What the owner meets: `timestretch` in the drum engine list (shift + T1 on a drum sound that plays the drum
// sampler). Picked, each of the 24 keys plays its own slice of the kit's sample (the key's own start, end, pitch, play
// mode, direction, pan and gain, set with the drum sampler's knobs as before), either
//   repitch      faster or slower like a record, or
//   timestretch  at the key's own pitch while its length follows the tempo,
// made to last a chosen number of bars at the unit's tempo, or at its own speed ("free").
// Its page (T1) shows the two choices: a click of the blue knob switches repitch / timestretch, a click of the red knob
// steps the length: free, 1/4, 1/2, 1, 2, 4, 8 bars. They are the engine's two "more values" (base 65): kept with the
// sound, the same for all 24 keys.
//
// Threads. `ts_render` runs on the audio thread for one voice at a time and calls nothing: the sound-making is in
// ts_dsp.h, forced inline. The frame function reads where each drum sound's sample lies (op1f_sample_get, frame only)
// and hands it to `render` through single words. The input function only counts clicks; the frame function sets
// the values (op1f_more_set is frame-only).

#include "build_r6e_card.h"
#include "ts_dsp.h"

typedef unsigned int u32;

enum { ASK = 0, MODE = 0, LENGTH = 1, VOICE_BYTES = 128, FRAME_LEVEL_4 = 40, SLOTS = 8,
       KEY_BLUE_CLICK = 54, KEY_RED_CLICK = 57 };
static_assert(sizeof(ts::Voice) <= (unsigned)VOICE_BYTES, "a voice's memory fits what the recipe asks");

extern "C" const Op1fCard op1f_card_timestretch OP1F_NAMED("op1f_card_timestretch");

// ---- shared with render: single words ----
// Per drum sound: where its sample is (fixed for the run), and its shape: the room in frames with bit 31 set for
// stereo, 0 while not known. The frame function writes the shape 0 first, then the address, then the shape, so render
// never pairs a new shape with an old address.
static const short* volatile sample_data[SLOTS];
static volatile u32 sample_shape[SLOTS];

// ---- the audio thread ----
extern "C" unsigned ts_render(const Op1fDrumVoiceBlock* now) OP1F_NAMED("ts_render");
extern "C" unsigned ts_render(const Op1fDrumVoiceBlock* now) {
    int* out = now->out;
    ts::Voice* v = (ts::Voice*)now->state;
    if (v == 0 || now->bytes < sizeof(Op1fDrumVoiceBlock) || now->slot >= (u32)SLOTS) {
        for (u32 k = 0; k < 2u * (u32)ts::FRAMES; ++k) out[k] = 0;
        return 0;
    }
    unsigned count = 0;
    const int* more = op1f_more_of_drum_voice(now, &count);
    const int* key = now->values;
    u32 shape = sample_shape[now->slot];
    ts::In in;
    in.data = shape ? sample_data[now->slot] : 0;
    in.stereo = shape >> 31;
    in.room = shape & 0x7fffffffu;
    in.start = key[1];
    in.end = key[2];
    in.play = (u32)key[3] >> 29;
    in.reverse = (u32)key[4] >= 0x40000000u ? 1u : 0u;
    in.pan = key[5];
    in.gain = key[7];
    in.step = now->step;
    in.velocity = now->velocity;
    in.events = now->events;                           // the same bits as ts::BEGINS, ENDS, FRESH, CUT
    in.period = now->period;
    in.mode = (more && count > (unsigned)MODE) ? (u32)more[MODE] : (u32)ts::MODE_REPITCH;
    in.length = (more && count > (unsigned)LENGTH) ? (u32)more[LENGTH] : 0u;
    return ts::render(v, &in, out);
}

// ---- the page ----
static volatile u32 shown_where = 0, shown_how = 0;
static volatile u32 clicks_mode = 0, clicks_length = 0;    // counted by input, used by frame
static struct { u32 stood, mode_seen, length_seen, marked; } page;

extern "C" void ts_shown(unsigned where, unsigned how) OP1F_NAMED("ts_shown");
extern "C" void ts_shown(unsigned where, unsigned how) {
    shown_where = where;
    shown_how = how;
}

extern "C" int ts_input(const Op1fInput* e) OP1F_NAMED("ts_input");
extern "C" int ts_input(const Op1fInput* e) {
    if (e->key != (u32)KEY_BLUE_CLICK && e->key != (u32)KEY_RED_CLICK) return 0;
    if (e->what == (u32)OP1F_UP) return e->mine ? 1 : 0;          // the up of a click we took
    if (e->what != (u32)OP1F_DOWN || !e->mine || !(shown_how & (u32)OP1F_SHOWN_UP)) return 0;
    if (e->key == (u32)KEY_BLUE_CLICK) clicks_mode = clicks_mode + 1u;
    else clicks_length = clicks_length + 1u;
    return 1;
}

static const char* const LENGTH_NAMES[ts::LENGTHS] = {"free", "1/4 bar", "1/2 bar", "1 bar", "2 bars", "4 bars", "8 bars"};
static const unsigned BLUE = OP1F_COLOUR(0x3c, 0x60, 0x87), RED = OP1F_COLOUR(0xe5, 0x28, 0x17);
static const unsigned GREY = OP1F_COLOUR(0xa2, 0xa4, 0xa6), DARK = OP1F_COLOUR(0x37, 0x3d, 0x42);

static void centred(void* canvas, int middle, int y, const char* text, unsigned colour, int scale) {
    int n = 0;
    while (text[n]) ++n;
    op1f_paint_text(canvas, middle - (((6 * n - 1) * scale) >> 1), y, text, colour, scale);
}

static void paint(void* canvas, u32 where, u32 how) {
    int mode = 0, length = 0;
    int got_mode = op1f_more_heard(&op1f_card_timestretch, ASK, where, MODE, &mode);
    int got_length = op1f_more_heard(&op1f_card_timestretch, ASK, where, LENGTH, &length);
    centred(canvas, 240, 18, "timestretch", GREY, 2);
    centred(canvas, 120, 60, got_mode != 0 ? "-" : mode ? "stretch" : "repitch", BLUE, 3);
    centred(canvas, 120, 92, "blue click: mode", GREY, 1);
    centred(canvas, 360, 60, got_length != 0 || length < 0 || length >= ts::LENGTHS ? "-" : LENGTH_NAMES[length], RED, 3);
    centred(canvas, 360, 92, "red click: length", GREY, 1);
    op1f_paint_box(canvas, 16, 114, 448, 1, DARK);
    u32 slot = where - (u32)OP1F_PLACE_DRUM;
    u32 shape = slot < (u32)SLOTS ? sample_shape[slot] : 0u;
    centred(canvas, 240, 130, shape == 0 ? "no sample yet" : (shape >> 31) ? "kit sample: stereo" : "kit sample: mono", GREY, 1);
    centred(canvas, 240, 150, "the drum sampler's knobs set each key's start, end, pitch, play", GREY, 1);
    centred(canvas, 240, 162, "mode (loop or once), direction, pan and gain as before", GREY, 1);
    if (how & (u32)OP1F_SHOWN_OFF) centred(canvas, 240, 190, "switched off", RED, 2);
}

extern "C" void ts_frame(const Op1fFrame* now) OP1F_NAMED("ts_frame");
extern "C" void ts_frame(const Op1fFrame* now) {
    if (now->bytes < (u32)FRAME_LEVEL_4) return;
    if (!page.marked) page.marked = op1f_sample_1 + 1u;          // reads base 39's mark, so an older base names what it lacks
    if (!page.stood && op1f_page_stand_in(&op1f_card_timestretch, ASK, 0)) page.stood = 1;

    // Where each drum sound's sample is, for render.
    for (u32 s = 0; s < (u32)SLOTS; ++s) {
        Op1fSample got;
        got.bytes = 0;
        u32 shape = 0;
        if (op1f_sample_get(&op1f_card_timestretch, (u32)OP1F_PLACE_DRUM + s, &got) == 0 && got.bytes >= 36u && got.data != 0) {
            u32 room = got.room < 0x7fffffffu ? got.room : 0x7ffffffeu;
            shape = room | (got.stereo ? 0x80000000u : 0u);
        }
        if (shape != sample_shape[s] || (shape && got.data != sample_data[s])) {
            sample_shape[s] = 0;
            sample_data[s] = shape ? got.data : 0;
            sample_shape[s] = shape;
        }
    }

    // Clicks on the page become the sound's values.
    u32 where = shown_where, how = shown_how;
    u32 want_mode = clicks_mode, want_length = clicks_length;
    if ((how & (u32)OP1F_SHOWN_UP) && where >= (u32)OP1F_PLACE_DRUM && where < (u32)OP1F_PLACE_DRUM + (u32)SLOTS) {
        int value = 0;
        if (want_mode != page.mode_seen && op1f_more_get(&op1f_card_timestretch, ASK, where, MODE, &value) == 0)
            op1f_more_set(&op1f_card_timestretch, ASK, where, MODE, value ? 0 : 1);
        if (want_length != page.length_seen && op1f_more_get(&op1f_card_timestretch, ASK, where, LENGTH, &value) == 0)
            op1f_more_set(&op1f_card_timestretch, ASK, where, LENGTH, value + 1 >= ts::LENGTHS ? 0 : value + 1);
        if (now->page == &op1f_card_timestretch && now->canvas != 0) paint(now->canvas, where, how);
    }
    page.mode_seen = want_mode;
    page.length_seen = want_length;
}
