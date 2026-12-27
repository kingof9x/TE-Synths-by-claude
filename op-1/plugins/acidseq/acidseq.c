/* "clawd acid seq" for the original OP-1 (op1r sequencer plugin): makes 303-style bass lines of up to 64 steps and plays
 * them, with accents (loud notes) and slides (tied notes). Pick it in the sequencer list; it works for synth and drums.
 * It works the way the OP-1's finger sequencer does: each of the 24 keys holds a line of its own.
 *   Hold a key and its line plays. Press another key and the line changes to that key's; let it go with the first
 *   still down and the first key's line is back; let go of every key and it stops. With play set to latch a tap
 *   starts a line and shift + a key stops it. Shift + a key in hold mode chooses the key for the knobs, silently.
 * Press the red encoder for a new line in the chosen key, the white one for the line it had before (up to five back),
 * and the blue one to undo the last change, a turn or a press (up to five; with shift: a new line in every key). The
 * green encoder's press turns to the next of four pages:
 *   make    blue type 1..64   green density 0..100 %   white steps 1..64   red octaves (0, 0/+1, -1/+1, 0/+2, -1/+2)
 *           these four are the chosen key's own
 *   feel    blue accent 0..100   green slide 0..100 (how many; 50 is the type's own)   white gate 10..200 %
 *           red swing 0..100 (50 straight, lower: every second step late, higher: early)
 *   play    blue root (key, or C to B)   green transpose -12..+12   white rate (1/8, 1/16, 1/32)   red scale
 *   keys    blue change (step, bar, start)   green auto (a new line every 1, 2, 4 or 8 bars)   white play (hold,
 *           latch)   red line 1..99 (the chosen key's)
 * A line is fixed by its number: the same number always gives the same notes, so a line can be found again. The type
 * says what kind of line the number becomes; common/acidgen.h has the 64 types and makes the notes.
 * Accented notes play at velocity 127, the others at 80. A slide holds its note until the next one has started (a
 * tie). With acid rain (mono play mode) that gives the 303's accents and slides.
 * Not saved: it starts with its defaults (line 1 to 24 on the 24 keys) after every boot.
 * The OP-1 Field version is op-1-field/bass-drums-and-sequencer (acid seq); this is a new build on op1r's sequencer template, not that
 * code. The player part at the end follows op1r's template/seq/myseq.c and seq/oracle.c (Copyright (C) 2026 pcppcp).
 * Copyright (C) 2026 Callum (kingof9x) and Claude. GPL-3.0-or-later with the OP-1 firmware permission (see LICENSE
 * and NOTICE). */
#include "../../common/clawd.h"
#include "../../common/acidgen.h"

enum { AQ_STEPS = AG_STEPS, AQ_KEYS = 24, AQ_PAGES = 4, AQ_SCALES = 7, AQ_NONE = 0xFF, AQ_TIED = 0xFFFF,
       AQ_KEPT = 5 /* changes to undo, lines a key goes back to */, AQ_TURN_FRAMES = 40 /* a rest this long ends a turn */ };
enum { AQ_CHANGE_STEP, AQ_CHANGE_BAR, AQ_CHANGE_START };
static const uint8_t aq_rate_ticks[3] = { 48, 24, 12 };              /* 1/8 1/16 1/32 at 96 ticks per beat */
static const uint8_t aq_auto_bars[5] = { 0, 1, 2, 4, 8 };
static const char *const aq_rate_name[3] = { "1/8", "1/16", "1/32" };
static const char *const aq_page_name[AQ_PAGES] = { "make", "feel", "play", "keys" };
static const char *const aq_oct_name[5] = { "0", "0/+1", "-1/+1", "0/+2", "-1/+2" };
static const int8_t aq_oct_low[5] = { 0, 0, -1, 0, -1 }, aq_oct_high[5] = { 0, 1, 1, 2, 2 };
static const char *const aq_change_name[3] = { "step", "bar", "start" };
static const char *const aq_auto_name[5] = { "off", "1", "2", "4", "8" };
static const char *const aq_key_name[12] = { "f", "f#", "g", "g#", "a", "a#", "b", "c", "c#", "d", "d#", "e" };   /* the keyboard begins at F */
static const char *const aq_root_name[13] = { "key", "c", "c#", "d", "d#", "e", "f", "f#", "g", "g#", "a", "a#", "b" };
static const char *const aq_scale_name[AQ_SCALES] = { "minor", "phrygian", "dorian", "penta", "blues", "major", "chromatic" };
static const uint8_t aq_scale_len[AQ_SCALES] = { 7, 7, 7, 5, 6, 7, 12 };
static const uint8_t aq_scale[AQ_SCALES][12] = {
    { 0, 2, 3, 5, 7, 8, 10 }, { 0, 1, 3, 5, 7, 8, 10 }, { 0, 2, 3, 5, 7, 9, 10 }, { 0, 3, 5, 7, 10 },
    { 0, 3, 5, 6, 7, 10 }, { 0, 2, 4, 5, 7, 9, 11 }, { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 } };
typedef struct { uint8_t line, type, density, steps, octaves; } aq_key_t;   /* what one key keeps */
typedef struct {                          /* a line, made from a key and the settings */
    int8_t  semi[AQ_STEPS];               /* semitones above the root */
    uint8_t gate[AQ_STEPS], acc[AQ_STEPS];  /* AG_REST to AG_SLIDE; accented */
} aq_line_t;
typedef struct {                          /* settings for every key */
    uint8_t accent, slide, gate, swing;   /* % */
    uint8_t root, rate, scale;            /* root: 0 the key held, 1..12 = C2..B2 */
    int8_t  trans;
    uint8_t change, autob, latch;
} aq_set_t;
typedef struct { aq_key_t keys[AQ_KEYS]; aq_set_t set; } aq_moment_t;       /* what undo goes back to */
typedef struct {
    aq_key_t keys[AQ_KEYS];
    aq_set_t set;
    uint8_t chosen;                       /* the key the knobs and the screen are on */
    uint8_t page, ready;
    /* keys (UI thread) */
    uint32_t held;                        /* a bit per key held and playing */
    uint8_t note[AQ_KEYS];                /* the note each held key came with */
    uint16_t stamp[AQ_KEYS], presses;     /* when each was pressed, so that letting one go finds the one before */
    volatile uint8_t asked, asked_note;   /* the key whose line should play, and its note */
    volatile uint8_t running, remake;
    /* playing (the player's tick) */
    uint8_t playing, play_note;           /* the key whose line plays (AQ_NONE before the first step), and its note */
    aq_line_t line;                       /* that key's line */
    uint8_t step, loop_step;              /* the step that sounds (0xFF before the first); steps since the loop's top */
    uint8_t sounding, tied, pitch;        /* note id + 1 of the step's note, and of a slid note still held (0 = none); its note */
    uint8_t odd;                          /* the next step is the second of a pair, the one swing moves */
    uint16_t t, len, bar_steps;           /* ticks since the step started, its length with swing; steps toward auto */
    uint16_t pair_left, left;             /* ticks the pair's second step gets; ticks the note still has (AQ_TIED: to the next) */
    int32_t turn[4];                      /* encoder accumulators: one value per 1024 */
    /* the last changes (UI thread), the newest last */
    aq_moment_t undo[AQ_KEPT];
    aq_key_t before[AQ_KEYS][AQ_KEPT];    /* the lines each key had before the one it has */
    uint8_t undo_count, before_count[AQ_KEYS];
    uint8_t turning;                      /* the knob under way (its place + 1): its whole turn is one change */
    uint32_t turned_at;                   /* the frame it last moved */
} aq_seq_t;
static aq_seq_t aq[2];
static uint32_t aq_frames, aq_clock;
static uint32_t aq_gone;                  /* steps the screen's picture has moved on, for the skyline behind */
static uint8_t aq_was;                    /* the step it stood on last */

#ifdef OP1_HOST
void host_seq_note_on(int mode, int note, int vel);
void host_seq_note_off(int mode, int note);
#define AQ_NOTE_ON(m, n, k, v) (host_seq_note_on((m), (n), (v)), (n))
#define AQ_NOTE_OFF(m, id)     host_seq_note_off((m), (id))
static uint32_t aq_irq_off(void) { return 0; }
static void aq_irq_on(uint32_t m) { (void)m; }
#else
int  eu_fw_note_on(int pos, int note, int key, int vel);        /* core (seq/seq_core.c): notes through VoiceCtl */
void eu_fw_note_off(int midi);
#define AQ_NOTE_ON(m, n, k, v) eu_fw_note_on((m), (n), (k), (v))
#define AQ_NOTE_OFF(m, id)     eu_fw_note_off(id)
static uint32_t aq_irq_off(void) { uint32_t m; __asm__ volatile ("cli %0;" : "=d"(m) : : "memory"); return m; }
static void aq_irq_on(uint32_t m) { __asm__ volatile ("sti %0;" : : "d"(m) : "memory"); }
#endif

/* the first settings: a different line on every key */
static aq_seq_t *aq_get(int m)
{
    aq_seq_t *s = &aq[m & 1];
    if (!s->ready) {
        for (int k = 0; k < AQ_KEYS; k++) {
            s->keys[k].line = (uint8_t)(k + 1); s->keys[k].type = 10; s->keys[k].density = 70; s->keys[k].steps = 16; s->keys[k].octaves = 2;
        }
        s->set.accent = 50; s->set.slide = 50; s->set.gate = 100; s->set.swing = 50; s->set.rate = 1; s->set.root = 1;
        s->playing = AQ_NONE; s->step = 0xFF;
        s->ready = 1;
    }
    return s;
}

/* a key's line. Every choice is a fixed number per line and step, compared with a setting, so turning a setting only
 * adds or removes: it never reshuffles the line. */
static void aq_make(const aq_seq_t *s, int key, aq_line_t *l)
{
    const aq_key_t *k = &s->keys[key];
    const unsigned seed = 0xac1d0000u + k->line * 0x101u;
    const unsigned notes = ag_mix(seed + AG_SEED_NOTES), accents = ag_mix(seed + AG_SEED_ACCENTS);
    const unsigned gates = ag_mix(seed + AG_SEED_GATES), octaves = ag_mix(seed + AG_SEED_OCTAVES);
    const int n = aq_scale_len[s->set.scale];
    int degree = 0;
    for (int i = 0; i < AQ_STEPS; i++) {
        degree = ag_degree(notes, (unsigned)i, k->type, degree);
        int d = degree, oct = ag_octave(octaves, (unsigned)i, k->type, aq_oct_low[k->octaves], aq_oct_high[k->octaves]);
        while (d < 0) { d += n; oct--; }
        while (d >= n) { d -= n; oct++; }
        l->semi[i] = (int8_t)(aq_scale[s->set.scale][d] + 12 * oct);
        l->acc[i] = (uint8_t)ag_accent(accents, (unsigned)i, k->type, s->set.accent);
        l->gate[i] = (uint8_t)ag_gate(gates, (unsigned)i, k->type, k->density, s->set.slide);
    }
}

static void aq_off(int m, uint8_t *which)
{
    uint32_t im = aq_irq_off();
    int id = *which;
    *which = 0;
    aq_irq_on(im);
    if (id) AQ_NOTE_OFF(m, id - 1);
}
static void aq_silence(int m) { aq_off(m, &aq[m].sounding); aq_off(m, &aq[m].tied); }

static void aq_start(aq_seq_t *s)
{
    if (s->running) return;
    s->t = 0xFFFF; s->step = 0xFF; s->playing = AQ_NONE; s->loop_step = 0; s->bar_steps = 0; s->odd = 0;
    s->running = 1;
}
static void aq_stop(int m) { aq[m & 1].running = 0; aq_silence(m & 1); }

/* byte by byte: the compiler turns a struct's copy into a call to memcpy, which a plugin cannot make */
static void aq_copy(void *to, const void *from, unsigned bytes)
{
    volatile uint8_t *a = (volatile uint8_t *)to;
    const uint8_t *b = (const uint8_t *)from;
    while (bytes--) *a++ = *b++;
}
/* before a change: what there is now goes on the undo pile, the oldest of five off it */
static void aq_remember(aq_seq_t *s)
{
    if (s->undo_count == AQ_KEPT) {
        for (int i = 0; i + 1 < AQ_KEPT; i++) aq_copy(&s->undo[i], &s->undo[i + 1], sizeof s->undo[i]);
        s->undo_count--;
    }
    aq_moment_t *now = &s->undo[s->undo_count++];
    aq_copy(now->keys, s->keys, sizeof now->keys);
    aq_copy(&now->set, &s->set, sizeof now->set);
}
/* the last change taken back */
static void aq_undo(int m)
{
    aq_seq_t *s = &aq[m & 1];
    if (!s->undo_count) return;
    const aq_moment_t *was = &s->undo[--s->undo_count];
    aq_copy(s->keys, was->keys, sizeof s->keys);
    aq_copy(&s->set, &was->set, sizeof s->set);
    if (!s->set.latch && !s->held) aq_stop(m);
    s->remake = 1;
}
/* the line the chosen key had before the one it has */
static void aq_previous(aq_seq_t *s)
{
    const int k = s->chosen;
    if (!s->before_count[k]) return;
    aq_remember(s);
    aq_copy(&s->keys[k], &s->before[k][--s->before_count[k]], sizeof s->keys[k]);
    s->remake = 1;
}

/* another line for a key: a number it does not have now. The one it had is kept, to go back to. */
static void aq_new_line(aq_seq_t *s, int key)
{
    if (s->before_count[key] == AQ_KEPT) {
        for (int i = 0; i + 1 < AQ_KEPT; i++) aq_copy(&s->before[key][i], &s->before[key][i + 1], sizeof s->before[key][i]);
        s->before_count[key]--;
    }
    aq_copy(&s->before[key][s->before_count[key]++], &s->keys[key], sizeof s->keys[key]);
    unsigned n = 1u + ((cw_hash(aq_clock + (unsigned)key * 7u, aq_frames + s->keys[key].line) * 99u) >> 8);
    if (n == s->keys[key].line) n = n % 99u + 1u;
    s->keys[key].line = (uint8_t)n;
    s->remake = 1;
}

/* a note key: its line plays (consumed, so the firmware does not sound the key itself). With shift the key is only
 * chosen for the knobs, and in latch mode the line stops. */
int acidseq_key_down(int m, int note, int key, int shift)
{
    aq_seq_t *s = aq_get(m);
    if (key < 0 || key >= AQ_KEYS) return 0;
    s->chosen = (uint8_t)key;
    if (shift) {
        if (s->set.latch) aq_stop(m);
        return 1;
    }
    s->held |= 1u << key;
    s->note[key] = (uint8_t)(note < 0 ? 0 : note > 127 ? 127 : note);
    s->stamp[key] = ++s->presses;
    s->asked_note = s->note[key]; s->asked = (uint8_t)key;
    aq_start(s);
    return 1;
}
/* a key let go (only keys this sequencer took): back to the key pressed last of those still held, or stop */
void acidseq_key_up(int m, int key)
{
    aq_seq_t *s = aq_get(m);
    if (key < 0 || key >= AQ_KEYS || !(s->held & (1u << key))) return;
    s->held &= ~(1u << key);
    if (s->set.latch) return;
    if (!s->held) { aq_stop(m); return; }
    int best = -1;
    for (int k = 0; k < AQ_KEYS; k++)
        if ((s->held & (1u << k)) && (best < 0 || (uint16_t)(s->presses - s->stamp[k]) < (uint16_t)(s->presses - s->stamp[best]))) best = k;
    s->asked_note = s->note[best]; s->asked = (uint8_t)best; s->chosen = (uint8_t)best;
}
void acidseq_page(int m) { aq_seq_t *s = aq_get(m); s->page = (uint8_t)((s->page + 1) % AQ_PAGES); }
/* an encoder's press: blue undoes the last change (with shift: a new line in every key), green turns the page, white
 * brings back the chosen key's line before, red makes it a new one */
void acidseq_press(int m, int knob, int shift)
{
    aq_seq_t *s = aq_get(m);
    if (knob == 1) { acidseq_page(m); return; }
    s->turning = 0;
    if (knob == 0 && !shift) { aq_undo(m); return; }
    if (knob == 2) { aq_previous(s); return; }
    aq_remember(s);
    if (knob == 0) for (int k = 0; k < AQ_KEYS; k++) aq_new_line(s, k);
    else aq_new_line(s, s->chosen);
}

static int aq_clamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

void acidseq_turn(int m, int knob, int delta)
{
    aq_seq_t *s = aq_get(m);
    if (knob < 0 || knob > 3) return;
    if ((s->turn[knob] > 0 && delta < 0) || (s->turn[knob] < 0 && delta > 0)) s->turn[knob] = 0;
    s->turn[knob] += delta;
    int d = s->turn[knob] / 1024;
    if (!d) return;
    s->turn[knob] -= d * 1024;
    aq_key_t *k = &s->keys[s->chosen];
    const uint8_t place = (uint8_t)(s->page * 4 + knob + 1);
    if (s->turning != place || aq_frames - s->turned_at >= AQ_TURN_FRAMES) aq_remember(s);   /* a whole turn is one change */
    s->turning = place; s->turned_at = aq_frames;
    switch (s->page * 4 + knob) {
    case 0: k->type = (uint8_t)aq_clamp(k->type + d, 1, AG_TYPES); break;
    case 1: k->density = (uint8_t)aq_clamp(k->density + d * 2, 0, 100); break;
    case 2: k->steps = (uint8_t)aq_clamp(k->steps + d, 1, AQ_STEPS); break;
    case 3: k->octaves = (uint8_t)aq_clamp(k->octaves + d, 0, 4); break;
    case 4: s->set.accent = (uint8_t)aq_clamp(s->set.accent + d * 5, 0, 100); break;
    case 5: s->set.slide = (uint8_t)aq_clamp(s->set.slide + d * 5, 0, 100); break;
    case 6: s->set.gate = (uint8_t)aq_clamp(s->set.gate + d * 5, 10, 200); break;
    case 7: s->set.swing = (uint8_t)aq_clamp(s->set.swing + d, 0, 100); break;
    case 8: s->set.root = (uint8_t)aq_clamp(s->set.root + d, 0, 12); break;
    case 9: s->set.trans = (int8_t)aq_clamp(s->set.trans + d, -12, 12); break;
    case 10: s->set.rate = (uint8_t)aq_clamp(s->set.rate + d, 0, 2); break;
    case 11: s->set.scale = (uint8_t)aq_clamp(s->set.scale + d, 0, AQ_SCALES - 1); break;
    case 12: s->set.change = (uint8_t)aq_clamp(s->set.change + d, 0, 2); break;
    case 13: s->set.autob = (uint8_t)aq_clamp(s->set.autob + d, 0, 4); break;
    case 14:
        s->set.latch = (uint8_t)(d > 0);
        if (!s->set.latch && !s->held) aq_stop(m);                       /* back to hold with no key down: stop */
        break;
    case 15: k->line = (uint8_t)aq_clamp(k->line + d, 1, 99); break;
    }
    s->remake = 1;
}

/* one player tick (96 per beat) */
void acidseq_tick(int m)
{
    m &= 1;
    aq_seq_t *s = aq_get(m);
    aq_clock++;
    if (!s->running) return;
    if (s->sounding && s->left != AQ_TIED && --s->left == 0) aq_off(m, &s->sounding);
    s->t = (uint16_t)(s->t == 0xFFFF || s->t + 1 >= s->len ? 0 : s->t + 1);
    if (s->t == 0) {
        /* another key was asked for: its line takes over now, or once this one has played its round */
        int asked = s->asked;
        if (asked != s->playing && (s->playing == AQ_NONE || s->set.change != AQ_CHANGE_BAR || s->loop_step == 0)) {
            if (s->playing == AQ_NONE || s->set.change != AQ_CHANGE_STEP) { s->step = 0xFF; s->loop_step = 0; }   /* from its first step */
            s->playing = (uint8_t)asked; s->remake = 1;              /* change "step": it joins in at the same place */
        }
        if (asked == s->playing) s->play_note = s->asked_note;
        if (s->set.autob && s->bar_steps >= aq_auto_bars[s->set.autob] * 16) { s->bar_steps = 0; aq_new_line(s, s->playing); }
        if (s->remake) { s->remake = 0; aq_make(s, s->playing, &s->line); }
        const int steps = s->keys[s->playing].steps;
        int prev = s->step;
        s->step = (uint8_t)(prev == 0xFF || prev + 1 >= steps ? 0 : prev + 1);
        s->loop_step = (uint8_t)(s->loop_step + 1 >= steps ? 0 : s->loop_step + 1);
        s->bar_steps++;
        /* swing moves the second step of a pair: later under 50, earlier over it, half a step at most. The pair keeps
         * its length, so turning the knob while it plays never pushes the line off the beat. */
        if (!s->odd) {
            int base = aq_rate_ticks[s->set.rate];
            s->len = (uint16_t)(base + (50 - s->set.swing) * base / 100);
            s->pair_left = (uint16_t)(2 * base - s->len);
        } else s->len = s->pair_left;
        s->odd ^= 1;
        const int i = s->step, gate = s->line.gate[i];
        aq_off(m, &s->tied);
        if (gate == AG_REST) {
            if (s->left == AQ_TIED) aq_off(m, &s->sounding);         /* a slide ends at a rest */
            return;
        }
        int n = (s->set.root ? 35 + s->set.root : s->play_note) + s->set.trans + s->line.semi[i];
        while (n > 127) n -= 12;
        while (n < 0) n += 12;
        if (!(s->sounding && s->left == AQ_TIED && s->pitch == n)) { /* a slide into the same note: it goes on */
            if (s->sounding && s->pitch == n) aq_off(m, &s->sounding);
            /* a slide into this step: the note before is still held; it goes once this one has started */
            s->tied = s->sounding; s->sounding = 0;
            int id = AQ_NOTE_ON(m, n, s->playing, s->line.acc[i] ? 127 : 80);
            if (id >= 0) { s->sounding = (uint8_t)(id + 1); s->pitch = (uint8_t)n; }
            aq_off(m, &s->tied);
        }
        if (gate == AG_SLIDE) s->left = AQ_TIED;
        else {
            static const uint8_t base24[4] = { 0, 6, 12, 20 };       /* short, half and long, in 24ths of the step */
            int lasts = s->len * base24[gate] * s->set.gate / 2400;
            s->left = (uint16_t)(lasts < 1 ? 1 : lasts);
        }
    }
}

void acidseq_all_off(int m) { aq_silence(m & 1); }
void acidseq_midi_start(void)
{
    for (int m = 0; m < 2; m++)
        if (aq[m].running) { aq_silence(m); aq[m].t = 0xFFFF; aq[m].step = 0xFF; aq[m].loop_step = 0; aq[m].bar_steps = 0; aq[m].odd = 0; }
}

/* ======================= screen (GUI thread) =======================
 * A map of the chosen key's whole line, up to 64 steps, runs along the top; the steps in the picture below are lighter
 * there and the one playing has an orange foot. Under it a night street: the line close up, ledges at the height of
 * their notes, red where accented, joined to the next where they slide, water for a rest. Clawd hops from note to note
 * in one place while the street goes past. The line's end is joined to its start, where a dashed post stands. The top
 * right names the chosen key, and the key playing when it is another. The four pages are tabs under the name. */
static aq_line_t aq_shown;

enum { AQ_HOME = 113, AQ_PITCH = 25, AQ_MAP_X = 10, AQ_MAP_Y = 33, AQ_MAP_W = 300, AQ_MAP_H = 17 };

/* a box that may begin left of the screen or end right of it */
static void aq_across(void *r, int x, int y, int w, int h, const uint8_t *c)
{
    if (x < 0) { w += x; x = 0; }
    if (x + w > 320) w = 320 - x;
    if (w > 0) cw_box(r, x, y, w, h, c);
}
/* how wide a step is drawn that has `room`: by its gate and the gate knob */
static int aq_wide(const aq_seq_t *s, int gate, int room)
{
    static const uint8_t part[4] = { 0, 82, 146, 201 };              /* of 256 */
    int w = gate == AG_SLIDE ? room : room * part[gate] * s->set.gate / 25600, most = room > 3 && gate != AG_SLIDE ? room - 1 : room;
    return w > most ? most : w < 2 ? 2 : w;
}

void acidseq_screen_draw(void *r, int m)
{
    static const char *const lab[AQ_PAGES][4] = { { "type", "density", "steps", "octaves" }, { "accent", "slide", "gate", "swing" },
                                                  { "root", "trans", "rate", "scale" }, { "change", "auto", "play", "line" } };
    m &= 1;
    aq_seq_t *s = aq_get(m);
    const aq_line_t *l = &aq_shown;
    const int chosen = s->chosen, playing = s->running ? s->playing : AQ_NONE, steps = s->keys[chosen].steps;
    aq_make(s, chosen, &aq_shown);
    aq_frames++;
    /* the pages, as tabs */
    for (int i = 0; i < AQ_PAGES; i++) {
        int on = i == s->page;
        cw_str_mid(r, 46 + 76 * i, 21, aq_page_name[i], 1, on ? CW_WHITE : CW_DIM);
        if (on) cw_box(r, 46 + 76 * i - 10, 30, 20, 1, CW_CLAWD);
    }
    int cur = playing == chosen && s->step != 0xFF ? s->step : -1;   /* Clawd runs on the key playing only */
    if (cur >= steps) cur = -1;                                      /* the line was just made shorter */
    const int at = cur >= 0 ? cur : 0, len = s->len ? s->len : 24;
    /* In the second half of a step Clawd leaps to the next one, and the street moves on by a step under it. */
    int32_t fr = cur >= 0 && s->t != 0xFFFF ? (int32_t)s->t * 32767 / len : 0;             /* how far through the step */
    if (fr > 32767) fr = 32767;
    int32_t leap = fr < 14746 ? 0 : (fr - 14746) * 20 / 11;                              /* the leap, 0..32767 */
    if (leap > 32767) leap = 32767;
    const int slip = (int)(AQ_PITCH * cw_ease_out2(leap) >> 15);
    if (at != aq_was) { if (cur >= 0) aq_gone++; aq_was = (uint8_t)at; }
    /* night: stars in letters, and a skyline of dots drifting past */
    for (int i = 0; i < 30; i++) {
        int x = 4 + (int)(cw_hash((unsigned)i, 11) % 52u) * 6, y = 52 + (int)(cw_hash((unsigned)i, 12) % 4u) * 6;
        if (cw_hash((unsigned)i, aq_frames / 44 + (unsigned)i) < 50) cw_str(r, x, y, "+", 1, CW_DIM);
        else cw_box(r, x + 2, y + 5, 1, 1, CW_DIM);
    }
    const unsigned drift = aq_frames / 24u + (aq_gone * AQ_PITCH + (unsigned)slip) / 8u;
    for (int y = 55; y < 104; y += 7)
        for (int x = 4; x < 320; x += 7) {
            unsigned u = (unsigned)x + drift, bld = u / 27u, q = u % 27u;
            int h = 18 + (int)(cw_hash(bld, 21) % 6u) * 7;
            if (q > 3 && y > 104 - h) cw_box(r, x, y, 1, 1, cw_hash(bld * 9u + q / 7u, (unsigned)y) < 30 ? CW_GREY : CW_DIM);
        }
    int low = 127, high = -128;                                      /* heights are spread over the whole line's range */
    for (int i = 0; i < steps; i++) {
        if (l->gate[i] == AG_REST) continue;
        if (l->semi[i] < low) low = l->semi[i];
        if (l->semi[i] > high) high = l->semi[i];
    }
    const int spread = high - low < 12 ? 12 : high - low;
#define AQ_ON(i) (l->gate[i] != AG_REST)
#define AQ_Y(i) (94 - (l->semi[i] - low) * 24 / spread)
#define AQ_TOP(j) (AQ_ON(j) ? AQ_Y(j) : 100)
    /* the map: the whole loop, a post every 16 steps */
    cw_box(r, AQ_MAP_X - 2, AQ_MAP_Y, AQ_MAP_W + 4, AQ_MAP_H, CW_FAINT);
    const int each = AQ_MAP_W * 256 / steps > 18 * 256 ? 18 * 256 : AQ_MAP_W * 256 / steps;
    for (int i = 0; i < steps; i++) {
        const int x = AQ_MAP_X + (i * each >> 8), room = AQ_MAP_X + ((i + 1) * each >> 8) - x;
        int off = i - at;                                            /* from Clawd, the shorter way round the loop */
        if (off * 2 > steps) off -= steps;
        if (off * 2 <= -steps) off += steps;
        if (i && !(i & 15)) cw_box(r, x - 1, AQ_MAP_Y + 2, 1, AQ_MAP_H - 4, CW_DIM);
        if (i == at) cw_box(r, x, AQ_MAP_Y + AQ_MAP_H - 2, room > 3 ? room - 1 : room, 2, CW_CLAWD);
        if (AQ_ON(i)) cw_box(r, x, AQ_MAP_Y + 12 - (l->semi[i] - low) * 10 / spread, aq_wide(s, l->gate[i], room), 1,
                             l->acc[i] ? CW_RED : off >= -4 && off <= 7 ? CW_WHITE : CW_GREY);
    }
    /* the street */
    for (int k = -5; k <= 9; k++) {
        int i = at + k;
        while (i < 0) i += steps;
        while (i >= steps) i -= steps;
        const int x = AQ_HOME + k * AQ_PITCH - slip, next = i + 1 >= steps ? 0 : i + 1;
        if (x <= -AQ_PITCH || x >= 320) continue;
        if (i == 0 && x >= 4) for (int y = 52; y < 104; y += 4) cw_box(r, x - 3, y, 1, 2, CW_GREY);
        if (!AQ_ON(i)) {                                             /* a rest: water */
            for (int q = 0; q < 2; q++)
                if (x + 4 + q * 7 >= 0 && x + 10 + q * 7 < 320)
                    cw_str(r, x + 4 + q * 7, 97, (q + (int)(aq_frames / 18)) & 1 ? "~" : "-", 1, CW_BLUE);
            continue;
        }
        const int y = AQ_Y(i), wide = aq_wide(s, l->gate[i], AQ_PITCH), w = wide < 7 ? 7 : wide;
        const uint8_t *c = l->acc[i] ? CW_RED : k == 0 && cur >= 0 ? CW_WHITE : CW_GREY;
        aq_across(r, x, y, w, 5, c);
        for (int yy = y + 8; yy < 101; yy += 6) {                    /* what holds the note up */
            aq_across(r, x + 3, yy, 1, 3, CW_DIM);
            if (w > 11) aq_across(r, x + 9, yy, 1, 3, CW_DIM);
        }
        if (l->gate[i] == AG_SLIDE && AQ_ON(next) && x >= 0 && x + AQ_PITCH + 2 < 320)
            cw_ln(r, x + AQ_PITCH - 4, y + 2, x + AQ_PITCH + 1, AQ_Y(next) + 2, 3, c);
    }
    cw_box(r, AQ_MAP_X, 105, AQ_MAP_W, 1, CW_FAINT);
    /* Clawd runs the line: a squash, up on a sine ease-out, down on a cubic ease-in, a squash on landing, leaning the
     * way it goes. Rests are swum. */
    {
        const int next = at + 1 >= steps ? 0 : at + 1;
        int y = AQ_TOP(at) + (int)((AQ_TOP(next) - AQ_TOP(at)) * (leap >> 3) >> 12) - (int)(9 * cw_arc(leap) >> 15);
        cw_pose p = { 0 };
        p.eyes = (int8_t)(cur >= 0 && AQ_ON(at) && l->acc[at] && fr < 16384 ? CW_EYES_HAPPY : cw_blink(aq_frames) ? CW_EYES_SHUT : CW_EYES_OPEN);
        p.squash = (int8_t)(cur < 0 ? 0 : fr < 5000 || (fr > 11000 && leap == 0) ? 2 : 0);
        p.arm_l = p.arm_r = (int8_t)(leap > 0 && leap < 30000 ? 2 : 0);
        p.lean = (int8_t)(leap > 0 ? 1 : 0);
        p.step = (int8_t)(leap > 0 ? 1 + ((leap >> 13) & 1) : 0);
        cw_clawd(r, AQ_HOME, y - 20 + (AQ_ON(at) ? 0 : 4), 2, &p);
    }

    const aq_key_t *k = &s->keys[chosen];
    char val[4][16], tag[32], *q = tag;
    switch (s->page) {
    case 0: cw_put(cw_put(cw_num(val[0], k->type), " "), ag_type_name(k->type)); cw_put(cw_num(val[1], k->density), "%"); cw_num(val[2], k->steps); cw_put(val[3], aq_oct_name[k->octaves]); break;
    case 1: cw_num(val[0], s->set.accent); cw_num(val[1], s->set.slide); cw_put(cw_num(val[2], s->set.gate), "%");
            cw_num(val[3], s->set.swing); break;
    case 2: cw_put(val[0], aq_root_name[s->set.root]);
            { char *q = val[1]; if (s->set.trans > 0) *q++ = '+'; cw_num(q, s->set.trans); }
            cw_put(val[2], aq_rate_name[s->set.rate]); cw_put(val[3], aq_scale_name[s->set.scale]); break;
    default: cw_put(val[0], aq_change_name[s->set.change]); cw_put(val[1], aq_auto_name[s->set.autob]); cw_put(val[2], s->set.latch ? "latch" : "hold");
            cw_num(val[3], k->line);
    }
    int16_t fill[4];
    {
        const int f[AQ_PAGES][4] = { { (k->type - 1) * 520, k->density * 327, (k->steps - 1) * 520, k->octaves * 8191 },
                                     { s->set.accent * 327, s->set.slide * 327, (s->set.gate - 10) * 172, s->set.swing * 327 },
                                     { s->set.root * 2730, (s->set.trans + 12) * 1365, s->set.rate * 16383, s->set.scale * 5461 },
                                     { s->set.change * 16383, s->set.autob * 8191, s->set.latch ? 32767 : 0, (k->line - 1) * 334 } };
        for (int i = 0; i < 4; i++) fill[i] = (int16_t)(f[s->page][i] > 32767 ? 32767 : f[s->page][i]);
    }
    q = cw_put(cw_put(cw_put(q, "key "), aq_key_name[chosen % 12]), chosen < 12 ? "1" : "2");
    if (playing != AQ_NONE && playing != chosen) cw_put(cw_put(cw_put(q, " plays "), aq_key_name[playing % 12]), playing < 12 ? "1" : "2");
    else cw_put(q, s->set.latch ? " latch" : " hold");
    cw_frame_draw(r, "clawd acid seq", tag, lab[s->page], (const char (*)[16])val, fill);
}

#ifndef OP1_HOST
/* ======================= firmware: the player and the plugin interface (as op1r's template/seq/myseq.c) =======================
 * key_down returns 1 for the note keys (consumed: the firmware does not sound them), so key_up (vt +0x1c, consumed
 * keys only, as op1r's oracle and dots) tells us when they are let go. */
#define AQ_MODE()   (*(volatile int *)0x01DE4C40 == 1)
#define AQ_SHIFT()  (*(volatile uint8_t *)0x01DD7F78)              /* shift held (as op1r's seq/oracle.c) */
#define SYNTH_OCT() (((const int *)0x01DFE4E0)[*(volatile int *)0xFF8016D4 & 7])
#define DRUM_OCT()  (((const int *)0x01DFE500)[*(volatile int *)0xFF8016D8 & 7])
static int aq_nop(void *self) { (void)self; return 0; }
static int aq_key_down(void *self, int key)
{
    uint32_t caller = OP1_SEQ_CALLER();
    (void)self;
    if (key < 0 || key > 23) return 0;
    int m = AQ_MODE();
    return acidseq_key_down(m, op1_seq_key_note(m, key, m ? DRUM_OCT() : SYNTH_OCT(), caller), key, AQ_SHIFT());
}
static void aq_key_up(void *self, int key)                           /* consumed keys only; both modes (a mode switch while held) */
{
    (void)self;
    acidseq_key_up(0, key); acidseq_key_up(1, key);
}
static void aq_reset(void *self) { (void)self; acidseq_all_off(AQ_MODE()); }
static void aq_ptick(void *self, int counter) { (void)self; (void)counter; acidseq_tick(AQ_MODE()); }
static void aq_pstop(void *self) { (void)self; acidseq_all_off(0); acidseq_all_off(1); }
static const uint32_t aq_vt[16] = {
    0, 0,  0, (uint32_t)aq_nop,  0, (uint32_t)aq_key_down,  0, (uint32_t)aq_key_up,
    0, (uint32_t)aq_reset,  0, (uint32_t)aq_ptick,  0, (uint32_t)aq_nop,  0, (uint32_t)aq_pstop };
static struct { const uint32_t *vt; uint32_t pad[7]; } aq_player = { aq_vt, { 0 } };
static volatile uint8_t acidseq_active[2];                           /* selected for synth / drum: written by the core */

static void *aq_player_get(void)
{
    if (!acidseq_active[AQ_MODE()]) return ((void *(*)(void))0x019ED460)();   /* the stock finger player */
    return &aq_player;
}
static int aq_pkey(int m, int code, int pressed, int knob, int shift)
{
    (void)code;
    if (knob < 0) return 0;
    if (pressed) acidseq_press(m, knob, shift);                      /* blue: a new line; the others: the next page */
    return 1;
}
static void aq_pturn(int m, int knob, int delta, int shift) { (void)shift; acidseq_turn(m, knob, delta); }

static void aq_scr_init(void *scr) { (void)scr; }
static void aq_scr_update(void *scr, int dt) { op1_screen_draw(scr, dt); acidseq_screen_draw(op1_raster(), AQ_MODE()); }
const op1_screen_t SCREEN_acidseq = { aq_scr_init, aq_scr_update };

const op1_seq_t SEQ_acidseq = { acidseq_active, aq_player_get, aq_pkey, aq_pturn, acidseq_midi_start, 0 };
#endif
