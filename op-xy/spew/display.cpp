#include "display.h"

// A big Clawd, side on, spews what the effect does out of its mouth, open as wide as
// the sound is loud: blocks for a stutter, once a repeat, and sparks for a ring. Some
// of them, and the small Clawds among them, are gone from one spot and there at
// another, and a small Clawd's landing opens a tunnel of frames behind it all
// (spewscene.h, the same scene as on the OP-1s). With Chaos, Feedback and Rate all
// past three quarters the picture tears: Clawd is cut into bands that slip sideways.
// Dry has no part in it, since it belongs to the mixer. When the gate closes Clawd
// shuts its eyes and smokes a moment. Nothing moves at rest.
//
// The device pays for every node that changes, so a frame moves half the picture: what
// flies in one, Clawd, the jet, the teleports and the tunnel in the next.
namespace spew {
using opxy::i32;
using opxy::u32;
using namespace opxy::draw;
namespace s = screen;

inline void display_reset(DisplayState& state) { state.started = 0; }

static inline i32 across(i32 x) { return s::mouth + (((x - SS_MOUTH_X) >> 6) * ((s::wide - s::mouth) * 100) >> 16); }
static inline i32 down(i32 y) { return s::bottom - 3 - ((y >> 6) * (s::bottom - s::top) >> 10); }

static inline void solid(Frame& frame, u32 node, i32 x, i32 y, i32 scale, u32 shade) {
    place(frame, node, clamp(x, -60, 600) * unit, clamp(y, -60, 300) * unit, clamp(scale, 64, 2 * unit), shade, Paint::fill_and_stroke);
}
static inline void hollow(Frame& frame, u32 node, i32 x, i32 y, i32 scale, u32 shade) {
    place(frame, node, clamp(x, -60, 600) * unit, clamp(y, -60, 300) * unit, clamp(scale, 64, 2 * unit), shade, Paint::stroke);
}
static inline void still(Frame& frame, u32 node, i32 x, i32 y) { place(frame, node, x * unit, y * unit, unit, 0, Paint::keep); }
static inline void hide_all(Frame& frame, u32 first, u32 count) { for (u32 i = 0; i < count; ++i) hide(frame, first + i); }

// How far a band of the torn picture has slipped, px: anew on every other step shown.
static inline i32 slip(const ss_scene& scene, u32 band, i32 heat) { return (ss_hash(scene.shown >> 1, band) - 128) * heat >> 9; }

static inline void draw_parts(Frame& frame, const DisplayState& state, i32 heat) {
    static const u32 colour[3] = {s::orange, s::light, s::white};
    const ss_scene& scene = state.scene;
    for (u32 i = 0; i < s::place_count; ++i) {
        const ss_part& part = state.parts[i];
        const i32 age = static_cast<i32>(scene.now - part.born), left = part.life - age;
        u32 shown = 0;
        i32 x = across(part.x);
        const i32 y = down(part.y);
        if (part.kind != SS_NONE && heat > 0) x += slip(scene, part.id & 31u, heat);
        const u32 shade = age < 60 ? s::white : left < 350 ? s::grey : colour[part.colour % 3u];
        if (part.kind == SS_SPARK) {
            shown = s::spark + i;
            solid(frame, shown, x, y, unit, age < 100 ? s::light : age < 300 ? s::middle : s::grey);
        } else if (part.kind == SS_CLAWD) {
            shown = s::small + i;
            solid(frame, shown, x, y, unit, scene.now - part.flash < static_cast<u32>(SS_FLASH_MS) ? s::white : s::orange);
        } else if (part.kind == SS_BLOCK && heat > 100 + (static_cast<i32>(part.id & 7u) << 4)) {
            shown = s::streak + i;
            solid(frame, shown, x, y, part.size * 3, shade);
        } else if (part.kind == SS_BLOCK && part.hollow) {
            shown = s::hollow + i;
            hollow(frame, shown, x, y, part.size * 2, shade + s::line_orange);
        } else if (part.kind == SS_BLOCK) {
            shown = s::solid + i;
            solid(frame, shown, x, y, part.size * 2, shade);
        }
        static const u32 kinds[5] = {s::solid, s::hollow, s::spark, s::streak, s::small};
        for (u32 k = 0; k < 5; ++k) if (kinds[k] + i != shown) hide(frame, kinds[k] + i);
    }
}

static inline void draw_tunnel(Frame& frame, const ss_scene& scene) {
    static const u32 ring[3] = {s::line_light, s::line_middle, s::line_grey}, stutter[3] = {s::line_orange, s::line_white, s::line_light};
    const i32 open = ss_tunnel_open(&scene), fx = across(scene.tunnel.x), fy = down(scene.tunnel.y);
    const i32 mx = s::wide / 2, my = (s::top + s::bottom) / 2;
    for (u32 i = 0; i < s::frame_count; ++i) {
        const i32 size = open && static_cast<i32>(i) < scene.tunnel.deep + 2 ? ss_tunnel_size(&scene, open, static_cast<int>(i)) : 0;
        if (size < 180) { hide(frame, s::frame + i); continue; }
        const u32 tint = static_cast<u32>(ss_tunnel_colour(&scene, static_cast<int>(i)));
        hollow(frame, s::frame + i, fx + ((mx - fx) * size >> 12), fy + ((my - fy) * size >> 12), size >> 2, i == 0 ? s::line_dark : scene.ring ? ring[tint] : stutter[tint]);
    }
}

static inline void draw_ghosts(Frame& frame, const ss_scene& scene) {
    for (u32 i = 0; i < s::ghost_count; ++i) {
        const ss_ghost& ghost = scene.ghosts[i];
        const i32 age = static_cast<i32>(scene.now - ghost.at);
        const i32 scale = ghost.kind == SS_CLAWD ? 2 * unit : ghost.size * 2;
        const i32 x0 = across(ghost.x0), y0 = down(ghost.y0), x1 = across(ghost.x1), y1 = down(ghost.y1);
        if (ghost.live) hollow(frame, s::gone + i, x0, y0, scale, age < 150 ? s::fine_grey : s::fine_dark);
        else hide(frame, s::gone + i);
        if (ghost.live && age < 160) solid(frame, s::trail + i, age < 80 ? x0 + (x1 - x0) / 4 : (x0 + x1) / 2, age < 80 ? y0 + (y1 - y0) / 4 : (y0 + y1) / 2, scale, age < 80 ? s::light : s::grey);
        else hide(frame, s::trail + i);
        for (u32 k = 0; k < 2; ++k) {
            const u32 node = s::landing + 2 * i + k;
            if (ghost.live && age < 240) hollow(frame, node, x1, y1, unit + static_cast<i32>(k) * 400 + age * 2, k ? s::fine_grey : s::fine_light);
            else hide(frame, node);
        }
    }
}

static inline void draw_jet(Frame& frame, const ss_scene& scene, bool on) {
    const i32 loud = ss_held(scene.level * 2, 0, 256);
    const u32 count = !on || scene.level < 10 ? 0 : static_cast<u32>(2 + (loud * 6 >> 8));
    for (u32 i = 0; i < s::bar_count; ++i) {
        if (i >= count || (scene.ring && (i & 1u))) { hide(frame, s::bar + i); continue; }
        const i32 size = (700 + loud * 4) * (170 + (ss_hash(scene.now >> 7, i) >> 1)) >> 8;
        solid(frame, s::bar + i, s::mouth + static_cast<i32>(i) * 11, s::bottom - 3 - (s::bottom - s::top) / 2 - s::clawd / 2, size, i < 2 ? s::white : scene.ring ? s::middle : (i & 1u) ? s::orange : s::light);
    }
}

static inline void draw_clawd(Frame& frame, const DisplayState& state, bool on, i32 heat) {
    const ss_scene& scene = state.scene;
    const i32 gape = on ? (64 + (3 * scene.level >> 2)) * 5 * s::clawd >> 9 : 0;
    if (heat > 0) {
        hide_all(frame, s::body, 5);
        hide_all(frame, s::shut, 2);
        for (u32 i = 0; i < s::band_count; ++i) {
            const i32 x = slip(scene, i + 40u, heat);
            solid(frame, s::band + i, x, 0, unit, s::orange);
            if (i & 1u) solid(frame, s::shade + i, x + 3 + (heat >> 5), 0, unit, i & 2u ? s::white : s::grey); else hide(frame, s::shade + i);
        }
        still(frame, s::bolt, slip(scene, 43u, heat), 0);
        still(frame, s::bolt + 1, slip(scene, 41u, heat), -2 * s::clawd);
        return;
    }
    hide_all(frame, s::band, s::band_count);
    hide_all(frame, s::shade, s::band_count);
    still(frame, s::body, 0, 0);
    still(frame, s::tail, 0, on ? 0 : 3 * s::clawd / 2);
    still(frame, s::tongue, 0, 0);
    still(frame, s::jaw, 0, -(gape / 2));
    still(frame, s::nose, 0, -gape);
    for (u32 k = 0; k < 2; ++k) {
        if (on) still(frame, s::bolt + k, 0, k ? -gape : 0); else hide(frame, s::bolt + k);
        if (on) hide(frame, s::shut + k); else still(frame, s::shut + k, 0, 0);
    }
}

// Four puffs from the mouth, one after the other, gone within 1.7 s of the gate closing.
static inline void draw_smoke(Frame& frame, const DisplayState& state, bool on) {
    const u32 since = state.scene.now - state.closed_at;
    for (u32 i = 0; i < s::puff_count; ++i) {
        const i32 age = static_cast<i32>(since) - static_cast<i32>(i) * 230;
        if (on || !state.closed_at || age < 0 || age >= 1000) { hide(frame, s::puff + i); continue; }
        const i32 sway = age % 400 < 200 ? age % 200 : 200 - age % 200;
        solid(frame, s::puff + i, s::mouth + age / 24 + sway / 20, s::bottom - 3 - (s::bottom - s::top) / 2 - age / 14, 400 + age, age < 500 ? s::grey : s::dark);
    }
}

inline void display(DisplayState& state, const opxy::EffectScreenInput& input, Frame& frame) {
    PageHeader header{};
    opxy::ui::ParameterHeader<params::kTable>(header).draw(input, frame);

    const bool fresh = !state.started;
    if (fresh) {
        state = DisplayState();
        state.started = 1;
    }
    const bool reduced = input.reducedMotion();
    if (!fresh) state.waited += static_cast<u32>(clamp(input.elapsed(), 0, 103));

    fxpage::read(state.heard, input);
    const bool open = state.heard.known && state.heard.level > 0;
    if (state.open && !open) state.closed_at = state.scene.now | 1u;
    state.open = open;

    const i32 chaos = fxpage::knob(input.normalized(params::Id::Chaos).toQ31()) >> 5;
    const i32 feedback = fxpage::knob(input.normalized(params::Id::Feedback).toQ31()) >> 5;
    const i32 turned = fxpage::knob(input.normalized(params::Id::Rate).toQ31());
    // A beat opens and closes the gate: the picture stays torn over the gaps, for half a second.
    const bool torn = open || (state.closed_at && state.scene.now - state.closed_at < 500u);
    const i32 heat = torn && !reduced ? ss_least(ss_heat(chaos), ss_least(ss_heat(feedback), ss_heat(turned >> 5))) : 0;

    if (reduced) {                                  // the mouth opens and shuts, and that is all
        state.scene.level = 0;
        if (fresh) hide_all(frame, 0, s::body);
        draw_clawd(frame, state, open, 0);
        return;
    }
    state.turn = (state.turn + 1) & 3u;
    if (fresh || (state.turn & 1u)) {
        const u32 tick = state.heard.known ? state.heard.tick : 58800u, time = state.heard.known ? state.heard.value : 2756u;
        const u32 loud = input.audio.words.size() > 4 ? input.audio.words.data()[4] : 0;
        ss_sound sound;
        sound.chaos = chaos;
        sound.feedback = feedback;
        sound.on = open;
        sound.steps = state.heard.count;
        sound.delay_ms = static_cast<int>(time * 743u >> 15);
        sound.step_ms = static_cast<int>((tick * fxc_rate_ticks[turned * FXC_RATES >> 15] >> 8) * 743u >> 15);
        sound.ring = time < 1000u && time + 2u < (tick * 12u >> 8);      // a stutter is a 32nd (12 ticks) or a 16th
        sound.level = open ? static_cast<int>(loud & 0x7fffu) : 0;
        const u32 ms = state.waited * 250u >> 8;
        state.waited = 0;
        ss_run(&state.scene, state.parts, s::place_count, &sound, static_cast<int>(ms));
        draw_parts(frame, state, heat);
    }
    if (fresh || !(state.turn & 1u)) {
        // Torn, there is more of everything: the tunnel and the teleports then take turns too.
        if (fresh || heat == 0 || state.turn == 0) draw_tunnel(frame, state.scene);
        if (fresh || heat == 0 || state.turn == 2) draw_ghosts(frame, state.scene);
        draw_jet(frame, state.scene, open);
        draw_clawd(frame, state, open, heat);
        draw_smoke(frame, state, open);
    }
}
}
