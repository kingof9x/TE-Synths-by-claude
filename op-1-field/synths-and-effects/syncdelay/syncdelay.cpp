// sync delay for the OP-1 Field: an effect in the unit's own lists of effects (a sound's, shift and T3, and the
// master's on the mixer), through level 8 of open-field's base. Clean repeats in time with the tempo that bounce
// left and right. It changes no place of the firmware and names no address of it. MIT, this repository.
//
//   time      the blue knob: 1/32, 1/16t, 1/16, 1/8t, 1/16., 1/8, 1/4t, 1/8., 1/4, 1/4., 1/2 of the unit's tempo
//             (t a triplet, . dotted). A new time fades in over 12 ms: no click, no pitch slide. 1/8. when picked
//   feedback  the second knob: how much of each repeat comes back as the next, 0 to 95 hundredths. 45
//   spread    the third knob: 0 repeats in the middle, 100 bounces all the way left and right. 100
//   mix       the red knob: 0 the sound as it came (bit for bit), 100 repeats only. 30
//   shift     and the four knobs: how much of tape tracks 1 to 4 goes into the effect, as the master's (fx.h). 100 each
// Switched off (T3 on its page), the repeats ring out and nothing new goes in; once they are silent it does nothing.
//
// The sound is fxcore.h's delay (16-bit lines: the unit's 32-bit samples are taken down to 16 bits on the way in,
// and the dry sound is left at full depth). Working memory: 512 KiB a place, two lines of 2.97 s. A time longer
// than that (a half note under 41 bpm) is halved until it fits, so it stays in time.
// On the audio thread: no allocation, no file, no call, nothing divided, no 64-bit product.
#include "build_r6e_card.h"
#include "fx.h"
#include "scene.h"

using namespace clawd;

enum { ASK = 0, VALUES = 4 };
enum { TIME = 0, FEEDBACK = 1, SPREAD = 2, MIX = 3 };
enum { STATE_BYTES = 524288, HEAD_BYTES = 256, LINE = (STATE_BYTES - HEAD_BYTES) / 4 };
static_assert(sizeof(fxc_delay) <= HEAD_BYTES, "the delay's head fits in front of its lines");

extern "C" const Op1fCard op1f_card_clawd_delay OP1F_NAMED("op1f_card_clawd_delay");

static fx::Scratch scratch;
static fx::Seen seen;
static fx::Sends sends;                                 // the master's, the one place the four sends work
static fx::Turns turns;

extern "C" void syncdelay_process(const Op1fEffectBlock* now) OP1F_NAMED("syncdelay_process");
extern "C" void syncdelay_process(const Op1fEffectBlock* now) {
    if (now->bytes < (u32)fx::BLOCK_LEVEL_8 || now->state == 0) return;
    fxc_delay* delay = (fxc_delay*)now->state;
    short* lines = (short*)now->state + HEAD_BYTES / 2;
    if (now->fresh) fxc_delay_start(delay, lines, lines + LINE, LINE);     // the lines forgotten, not cleared
    const u32 on = now->on;
    if (!on && fxc_delay_silent(delay)) return;           // switched off and rung out: the sound goes by
    const int* v = now->values;
    const u32 time = fxc_frames(fx::tick_q8(now->period), fxc_length_ticks[fx::held(v[TIME], 0, FXC_LENGTHS - 1)], LINE);
    const int feedback = fx::q15(fx::held(v[FEEDBACK], 0, 95)), spread = fx::q15(fx::held(v[SPREAD], 0, 100));
    const u32 mix = fx::gain(fx::held(v[MIX], 0, 100)), keep = on ? (u32)fx::UNITY - mix : (u32)fx::UNITY;
    const u32 frames = now->frames > (u32)fx::FRAMES ? (u32)fx::FRAMES : now->frames;
    int* left = now->left;
    int* right = now->right;
    const u32 loud = fx::take(scratch, left, right, frames);
    fx::hold_back(sends, scratch, now, frames, now->fresh != 0);
    fxc_delay_block(delay, scratch.left, scratch.right, frames, time, feedback, spread, (int)on);
    if (mix != 0)                                         // at mix 0 the buffers are not written
        for (u32 i = 0; i < frames; ++i) {
            left[i] = fx::add(fx::scaled(left[i], keep), fx::scaled(scratch.left[i] << 16, mix));
            right[i] = fx::add(fx::scaled(right[i], keep), fx::scaled(scratch.right[i] << 16, mix));
        }
    if (now->place == seen.where) {
        if (loud > seen.loud) seen.loud = loud;
        seen.period = now->period;
    }
}

// ---------------------------------------------------------------- the page, on the display thread

extern "C" void syncdelay_shown(unsigned where, unsigned how) OP1F_NAMED("syncdelay_shown");
extern "C" void syncdelay_shown(unsigned where, unsigned how) {
    seen.where = where;
    seen.how = how;
}

static const char* const NAMES[VALUES] = {"time", "feedback", "spread", "mix"};
static struct { fx::Ear ear; u32 stood; } page;

// Clawd stands on a pillar of rock in a canyon at night and shouts HEY whenever a sound comes in. The voice crosses to
// the left wall in the time the delay takes, and the rock lights up around where it lands as the repeat sounds; then it
// crosses to the right wall, and so on, dimmer by the feedback. The spread is how far apart the walls stand.
enum { WALLS = 4, SOUTH = scene::BOTTOM, FLOOR = 141 };

struct Canyon {
    int middle, near[WALLS], edge[WALLS][2], jag[WALLS][26], lit[2], ring[2], flash[2], moon_x, y, down, grain[WALLS][2];
    // The walls' edges on this row, from the middle: four a side, each further back and higher than the one before.
    void row(int at) {
        y = at;
        const int q = at - scene::TOP;
        down = at - (FLOOR - 28);
        for (int n = 0; n < WALLS; ++n)
            for (int e = 0; e < 2; ++e) {
                const int wave = sine(q * 321 + n * 20861 + e * 10430), step = scatter((u32)((q * 9) >> 7) + (u32)n * 31u, (u32)e + 7u) - 128;
                edge[n][e] = near[n] + ((wave * (n * 8 - 7)) >> 14) + ((step * (17 - 2 * n)) >> 8) - ((q - 45) * 3 >> 4);
                grain[n][e] = (scatter((u32)(q >> 3) + (u32)n * 9u, (u32)e) * (n < 2 ? 40 : 20)) >> 8;
            }
    }
    int operator()(int x) const {
        const int e = x > middle ? 1 : 0, dx = e ? x - middle : middle - x;
        static const short BASE[WALLS] = {77, 61, 43, 31}, RIM[WALLS] = {87, 61, 36, 20}, SLOPE[WALLS] = {16, 18, 21, 26}, GLOW[WALLS] = {256, 192, 128, 77};
        const int bay = (x * 27) >> 9;
        for (int n = 0; n < WALLS; ++n) {
            const int depth = dx - edge[n][e];
            if (depth <= 0 || (n && y <= jag[n][bay])) continue;
            const int rim = 256 - depth * SLOPE[n];
            int v = ((BASE[n] * scene::up_to(256 - depth, 256)) >> 8) + grain[n][e] + (rim > 0 ? (rim * RIM[n]) >> 8 : 0);
            if (lit[e]) {
                const int off = scene::size(scene::far(depth, (down * 13) >> 4) - ring[e]);
                int glow = off < 24 ? ((24 - off) * 11 * lit[e]) >> 8 : 0;
                if (depth < 14) glow += flash[e];
                v += (glow * GLOW[n]) >> 8;
                if (v > 235 && n == 0 && lit[e] > 100) return 256 | (int)scene::TINT;
            }
            return scene::up_to(v, 256);
        }
        const int mx = x - moon_x, my = y - 57;
        if (mx * mx + my * my < 21 * 21) return scatter((u32)((mx + 32) >> 3), (u32)((my + 32) >> 3)) > 200 ? 150 : 246;   // the moon
        if (y >= FLOOR) return 24;
        if (scatter((u32)x, (u32)y) > 251) return 130;                                                                    // a star
        return scene::up_to(76 - scene::far(mx, my) + 21, 76);
    }
};

static void paint(void* canvas, u32 ms, u32 where, u32 how, bool shift) {
    int value[VALUES];
    for (u32 i = 0; i < (u32)VALUES; ++i) {
        value[i] = 0;
        op1f_param_heard(&op1f_card_clawd_delay, ASK, where, i, &value[i]);
    }
    const bool off = (how & (u32)OP1F_SHOWN_OFF) != 0;
    const int length = fx::held(value[TIME], 0, FXC_LENGTHS - 1), ticks = fxc_length_ticks[length];
    const int feedback = fx::q15(fx::held(value[FEEDBACK], 0, 95)), spread = fx::held(value[SPREAD], 0, 100);
    const int mix = fx::held(value[MIX], 0, 100);
    page.ear.listen(seen, ms);
    const u32 since = off ? 60000u : page.ear.since(ms);
    u32 every = fx::ticks_ms(seen.period ? seen.period : 60211200u, (u32)ticks);
    if (every < 1u) every = 1u;

    // where each sound's voice is now: how many crossings it has behind it, how far it is on this one, how strong
    struct Voice { int trip, on, strong; u32 age; } voice[fx::Ear::STARTS];
    u32 voices = 0, landed[2] = {99999u, 99999u};
    static Canyon canyon;
    canyon.lit[0] = canyon.lit[1] = 0;
    for (u32 n = 0; n < (u32)fx::Ear::STARTS && !off; ++n) {
        if (!page.ear.at[n]) continue;
        u32 age = ms - page.ear.at[n];
        int level = 9830 + ((22937 * fx::q15(mix)) >> 15);        // the first repeat as loud as the mix lets it, Q15
        for (int trip = 0; trip < 24 && level > 2000; ++trip) {
            if (age < every) {
                Voice& v = voice[voices++];
                v.trip = trip;
                v.on = (int)udiv(age << 8, every);
                v.strong = level >> 7;
                v.age = age;
                const int side = trip & 1 ? 0 : 1;
                if (trip && age < landed[side]) { landed[side] = age; canyon.lit[side] = v.strong; }
                break;
            }
            age -= every;
            if (trip) level = (level * feedback) >> 15;
        }
    }

    // the canyon
    const int sway = sine(spin(ms, 1027u)), middle = 240 + ((sway * 6) >> 14), half = 72 + ((spread * 307) >> 8);
    canyon.middle = middle;
    canyon.moon_x = middle - ((sway * 9) >> 14) + (half < 93 ? (half * 5) >> 3 : 58);
    for (int n = 0; n < WALLS; ++n) {
        canyon.near[n] = half - ((half * n * 51) >> 8);
        for (int k = 0; k < 26; ++k) canyon.jag[n][k] = scene::TOP - 26 + n * 17 + ((scatter((u32)(k + n * 50), 2u) * 17) >> 8);
    }
    for (int e = 0; e < 2; ++e) {
        const u32 age = landed[e];
        if (age >= 700u) { canyon.lit[e] = 0; continue; }
        const int strong = canyon.lit[e];
        canyon.lit[e] = (strong * (int)(700u - age) * 120) >> 16;                     // 1.28 of it at first, none after 0.7 s
        canyon.ring[e] = (int)(age * 41u) >> 8;
        canyon.flash[e] = age < 150u ? (strong * (int)(150u - age) * 5) >> 10 : 0;
    }
    scene::dots(canvas, 0, 480, scene::TOP, scene::BOTTOM, canyon);

    // mist on its floor
    for (int k = 0; k < 3; ++k)
        for (int x = 0; x < 480; x += 10) {
            const int v = sine(x * 222 + spin(ms, 1780u + (u32)k * 500u) + k * 20860) + sine(x * 549 - spin(ms, 1271u));
            if (v > 5000) op1f_paint_box(canvas, x, FLOOR + 5 + k * 5, v > 16384 ? 6 : 3, 2, v > 20000 ? MID : DIM);
        }

    // the voices: arcs of dots from wall to wall, and what comes back from the rock
    static const char LEAD[8] = {0, 0, 2, 4, 7, 11, 16, 22};
    const int reach = (half * 230) >> 8;
    for (u32 n = 0; n < voices; ++n) {
        const Voice& v = voice[n];
        const int toward = v.trip & 1 ? 1 : -1, from = v.trip ? -toward * reach : 0, to = toward * reach;
        for (int j = 0; j < 3; ++j) {
            const int on = v.on - j * 20;
            if (on < 0) continue;
            const int x = middle + from + (((to - from) * on) >> 8), strong = v.strong - j * (v.strong >> 2), z = strong > 170 ? 4 : strong > 70 ? 3 : 2;
            const int step = 4 + (on >> 6);
            const unsigned colour = scene::grey(strong);
            for (int h = -7; h <= 7; ++h) {
                const int y = FLOOR - 30 + h * step;
                if (y >= scene::TOP && y + z <= SOUTH) op1f_paint_box(canvas, x - toward * LEAD[h < 0 ? -h : h], y, z, z, colour);
            }
        }
        if (v.trip && v.age < 500u) {
            const int scale = v.strong > 140 ? 3 : v.strong > 64 ? 2 : 1, w = 17 * scale;
            const int x = v.trip & 1 ? middle - half - (w >> 1) : middle + half - (w >> 1);
            const int rise = (21 * slowing((int)(v.age >> 1))) >> 8;
            const int tx = clamp(x, 4, 476 - w), ty = 84 - (v.trip & 3) * 11 - rise;
            op1f_paint_box(canvas, tx - 2, ty - 1, w + 4, 7 * scale + 2, BLACK);
            op1f_paint_text(canvas, tx, ty, "hey", v.age < 80u ? WHITE : scene::grey(v.strong - (int)(v.age >> 3)), scale);
        }
    }

    // the pillar, and Clawd on it
    for (int y = FLOOR, r = 0; y < SOUTH; y += 5, ++r)
        for (int x = -34, c = 0; x < 34; x += 5, ++c)
            op1f_paint_box(canvas, middle + x + (r & 1) * 2, y, 4, 4, r == 0 ? LIGHT : scatter((u32)(c >> 1), (u32)r) > 150 ? GREY : DIM);
    Pose pose;
    const bool shout = since < 260u;
    pose.eyes = off || shout ? SHUT : blink(ms) ? SHUT : OPEN;
    if (shout) {
        pose.left = pose.right = 3;
        pose.lift = -(int)((260u - since) >> 7);
    } else if (landed[0] < 700u || landed[1] < 700u) lean(pose, landed[0] < landed[1] ? -200 : 200, 4);      // it looks where the echo came from
    else if (!off) idle(pose, since, 4);
    body(canvas, middle - 24, FLOOR - 40, 4, pose);
    if (shout) {
        op1f_paint_box(canvas, middle - 7, FLOOR - 20, 14, 10, BLACK);
        centred(canvas, middle, 68 - (int)((since * 13u) >> 8), "HEY", WHITE, 3);
    }

    clawd::header(canvas, "clawd delay", fxc_length_name[length], shift, off);
    if (shift) { fx::send_slots(canvas, &op1f_card_clawd_delay, ASK, where); return; }
    for (u32 i = 0; i < (u32)VALUES; ++i) {
        screen::Text t;
        if (i == (u32)TIME) t.put(fxc_length_name[length]);
        else t.put(value[i]).put("%");
        const int most = i == (u32)TIME ? FXC_LENGTHS - 1 : i == (u32)FEEDBACK ? 95 : 100;
        clawd::slot(canvas, i, NAMES[i], (int)udiv((u32)fx::held(value[i], 0, most) << 10, (u32)most), t.s);
    }
}

extern "C" void syncdelay_frame(const Op1fFrame* now) OP1F_NAMED("syncdelay_frame");
extern "C" void syncdelay_frame(const Op1fFrame* now) {
    if (now->bytes < (u32)fx::FRAME_LEVEL_4) return;
    if (!page.stood && op1f_page_stand_in(&op1f_card_clawd_delay, ASK, 0)) page.stood = 1;
    const u32 how = seen.how, where = seen.where;
    turns.apply(&op1f_card_clawd_delay, ASK, where);
    if (now->page == &op1f_card_clawd_delay && now->canvas != 0 && (how & (u32)OP1F_SHOWN_UP)) paint(now->canvas, now->ms | 1u, where, how, now->shift != 0);
}

// Shift and a knob on the page: how much of that tape track the effect hears. Everything else is the unit's.
extern "C" int syncdelay_input(const Op1fInput* e) OP1F_NAMED("syncdelay_input");
extern "C" int syncdelay_input(const Op1fInput* e) { return turns.note(e); }
