// Clawd patched with dotted cables to two wheels of paisleys, after the art printed on the module the sound comes from.
// The wave runs round inside each paisley: the model gives its turns and its overtone, timbre how high that stands, color
// how bright a second one is; fm depth shakes it at the fm ratio, drift bends it slowly, bits step its height and rate
// holds it. The wheels turn against each other while a note sounds, and the cables swing as the wave does. A note sends a
// light round the lace and out along the cables, swells the waves, and makes Clawd hop and lean, one way then the other
// (clawd_motion.h); nothing moves at rest.
//
// The waves and the cables are six outlines (tools/make_panel.py). Reshaping or turning one redraws the whole of it, so
// the work goes round in four frames: one wheel turns, then the other's waves and a cable are reshaped, and the same again
// the other way about.
#include "display.h"
#include "fm.h"
#include "lofi.h"
#include "models.hpp"

namespace macroosc {
// The model's code is also the first control's value.
// A press switches between two pages (definition.json "press": "page"). The
// artwork covers the stock header and draws both: page 1 on top, page 2 under
// it. The page being edited is the stock header's size on its stepped bar; the
// other is smaller and grey. A switch grows and shrinks the rows in place.
const unsigned kModels = sizeof(models) / sizeof(models[0]);
// Parameter slots (definition.json); page 2 is slots 5, 6, 7 and 4 on positions 0..3.
const unsigned kModelSlot = 0, kTimbreSlot = 1, kColorSlot = 2, kRatioSlot = 3, kDepthSlot = 4, kBitsSlot = 5,
               kRateSlot = 6, kDriftSlot = 7;
const unsigned kPages[2][4] = {{kModelSlot, kTimbreSlot, kColorSlot, kRatioSlot},
                               {kBitsSlot, kRateSlot, kDriftSlot, kDepthSlot}};
// Positions, Q10 pixels, on the stock header's columns: titles at each column's
// left, values 65 pixels in. Each row's top with its page edited and with the
// other page edited: page 1 stays at the top, and page 2 sits under page 1's
// bar or moves up 2 pixels into its own. An edited row has the stock header's
// baselines on the bar; a grey row has one baseline.
const opxy::i32 kColumn = 120 << 10, kTitleX = 5 << 10, kValueX = 65 << 10, kBarStep = 60 << 10;
const opxy::i32 kEditedTop[2] = {0, 18 << 10}, kGreyTop[2] = {0, 20 << 10};
const opxy::i32 kTitleY = 10 << 10, kValueY = 17818, kGreyY = 13 << 10;
// The bright values are authored at the header's 20 px and the grey ones at
// 13 px, so each rests at unit scale: 13 px is 666/1024 of 20, and 20 px is
// 1575/1024 of 13.
const opxy::i32 kGrowScale = 666, kShrinkScale = 1575;
// A switch grows the edited row and shrinks the other on an exponential
// ease-out: the distance left halves every 21 ms, so it is within 1% after
// 0.15 s, when it settles.
const opxy::i32 kSettle = 154;            // 0.15 s, Q10
const unsigned kOctavesPerQ10 = 1496;     // Q15 halvings per Q10 second: one per 21 ms

// Round only the screen caption; the parameter keeps its full Q31 precision.
inline void amount(char* out, unsigned capacity, opxy::i32 value) {
    const unsigned p = value < 0 ? 0 : ((static_cast<unsigned>(value) >> 10) * 100 + (1u << 20)) >> 21;
    char text[4];
    unsigned n = 0;
    if (p >= 100) text[n++] = '1';
    if (p >= 10) text[n++] = static_cast<char>('0' + p / 10 % 10);
    text[n++] = static_cast<char>('0' + p % 10);
    text[n] = 0;
    opxy::draw::copy(out, capacity, text);
}
// One decimal place; audio retains the full interpolated Q16 ratio.
inline void ratio(char* out, unsigned capacity, unsigned q16) {
  const unsigned tenths = (q16 * 10 + 32768) >> 16;
  char text[4] = {static_cast<char>('0' + tenths / 10), '.', static_cast<char>('0' + tenths % 10), 0};
  opxy::draw::copy(out, capacity, text);
}
inline void bits(char* out, unsigned capacity, unsigned count) {
  char text[3] = {static_cast<char>(count >= 10 ? '1' : '0' + count), static_cast<char>('0' + count % 10), 0};
  opxy::draw::copy(out, capacity, count >= 10 ? text : text + 1);
}
// The held sample rate in kHz: whole above 10, else with one decimal.
inline void rate(char* out, unsigned capacity, unsigned step) {
  const unsigned hz = (44100u * step) >> 16;
  char text[5];
  if (hz >= 9950) {
    const unsigned k = (hz + 500) / 1000;
    text[0] = static_cast<char>('0' + k / 10);
    text[1] = static_cast<char>('0' + k % 10);
    text[2] = 'k';
    text[3] = 0;
  } else {
    const unsigned tenths = (hz + 50) / 100;
    text[0] = static_cast<char>('0' + tenths / 10);
    text[1] = '.';
    text[2] = static_cast<char>('0' + tenths % 10);
    text[3] = 'k';
    text[4] = 0;
  }
  opxy::draw::copy(out, capacity, text);
}
// A slot's value as the header rows show it.
inline void caption(char* out, unsigned capacity, unsigned slot, const opxy::SynthScreenInput& input, unsigned model) {
  const opxy::i32 value = input.slots()[slot];
  switch (slot) {
    case kModelSlot: opxy::draw::copy(out, capacity, models[model].code); break;
    case kRatioSlot: ratio(out, capacity, RatioQ16FromParameter(value)); break;
    case kBitsSlot: bits(out, capacity, BitsFromParameter(value)); break;
    case kRateSlot: rate(out, capacity, RateStepQ16(value)); break;
    default: amount(out, capacity, value); break;
  }
}
// Between where a switch settles and where it started: `left` (Q16) of the way back.
inline opxy::i32 between(opxy::i32 settled, opxy::i32 start, unsigned left) {
  return settled + ((start - settled) * static_cast<opxy::i32>(left >> 6) >> 10);
}

// A sine of a phase in turns (Q16), Q10.
inline opxy::i32 wave(opxy::i32 turns_q16) {
  return opxy::draw::sine(static_cast<opxy::i32>((static_cast<unsigned>(turns_q16) & 65535u) * 225u >> 12));
}
// A Q31 control as Q15, 0..32767.
inline opxy::i32 knob(opxy::i32 value) { return value < 0 ? 0 : value >> 16; }
// 65536 / n, for stepping a height to whole steps of n px without dividing.
const unsigned kInverse[13] = {0, 65536, 32768, 21846, 16384, 13108, 10923, 9363, 8192, 7282, 6554, 5958, 5462};

// The wave at a phase (turns, Q16): the model's overtone, as strong as timbre. Q10 of up to 1, and 1.2 more with timbre.
inline opxy::i32 tone(opxy::i32 phase, unsigned model, opxy::i32 timbre) {
  return wave(phase) + (wave(phase * static_cast<opxy::i32>(2 + (model & 3))) * (timbre >> 5) * 5 >> 12);
}
inline opxy::u32 next_key(DisplayState& state) { return ++state.key ? state.key : ++state.key; }
// How far a wheel is turned, tenths of a degree 0 to 3599: a turn takes 24 s, and drift makes it waver.
inline opxy::i32 angle_of(const DisplayState& state, opxy::i32 drift) {
  const opxy::i32 a = static_cast<opxy::i32>(state.clock % 24576u) * 75 / 512 + (wave(state.sway) * (drift >> 9) >> 10);
  return a < 0 ? a + 3600 : a >= 3600 ? a - 3600 : a;
}

// One wheel's two waves, reshaped: `side` 0 is the left wheel, 1 its mirror image.
inline void waves(DisplayState& state, const opxy::SynthScreenInput& input, Frame& frame, unsigned side, unsigned model) {
  namespace s = screen;
  const opxy::i32 timbre = knob(input.slots()[kTimbreSlot]);
  const opxy::i32 depth = knob(input.slots()[kDepthSlot]), drift = knob(input.slots()[kDriftSlot]);
  const opxy::i32 ratio = static_cast<opxy::i32>(RatioQ16FromParameter(input.slots()[kRatioSlot]) >> 6);  // Q10, 0.5 to 8
  const opxy::i32 live = (1536 + (timbre >> 3)) * (512 + (state.energy >> 1)) >> 10;     // Q10 px; a note swells it
  const opxy::i32 turns = static_cast<opxy::i32>(3 + model * 4 / kModels);
  // Rate holds a height over 1 to 6 points; bits step it by up to 5 px.
  const unsigned hold = 1 + static_cast<unsigned>((32767 - knob(input.slots()[kRateSlot])) * 5 >> 15);
  const unsigned bits = BitsFromParameter(input.slots()[kBitsSlot]);
  const unsigned step = bits >= 10 ? 0 : 10 - bits;                 // half px
  Frame::path_type& one = frame.paths[s::wave + 2 * side];
  Frame::path_type& other = frame.paths[s::wave + 2 * side + 1];
  opxy::i32 height = 0;                                             // Q10 px
  for (unsigned k = 0; k < s::samples; ++k) {
    if (k % hold == 0) {
      const opxy::i32 f = static_cast<opxy::i32>(k) * 1024 / static_cast<opxy::i32>(s::samples - 1);  // along the wave, Q10
      const opxy::i32 shake = depth * wave((f * ratio >> 4) - state.shake) >> 11;      // turns Q16, up to a quarter
      const opxy::i32 sway = (drift * wave(f * 151 + state.sway) >> 10) * 358 >> 10;   // up to 0.35 turns
      height = tone(f * turns * 64 - state.scroll + shake + sway, model, timbre) * live >> 10;
      height = height * wave(f * 32) >> 10;                         // nothing at the tail's two ends
      height = opxy::draw::clamp(height, -7168, 7168);
      if (step) height = static_cast<opxy::i32>(((height >> 4) + static_cast<opxy::i32>(step) * 512) * static_cast<opxy::i32>(kInverse[step]) >> 21) * static_cast<opxy::i32>(step) * 512 - static_cast<opxy::i32>(step) * 8192;
    }
    const opxy::i32 x = s::wave_at[k][0] * 4 + (s::wave_out[k][0] * height >> 8), y = s::wave_at[k][1] * 4 + (s::wave_out[k][1] * height >> 8);
    one.points[k].x = side ? -x : x;
    one.points[k].y = y;
    other.points[k].x = side ? x : -x;
    other.points[k].y = -y;
  }
  one.key = next_key(state);
  other.key = next_key(state);
}

// A wheel, turned: every part of it at once, so that none lags behind. The flowers in the heads turn the other way.
inline void turned(const DisplayState& state, const opxy::SynthScreenInput& input, Frame& frame, unsigned side) {
  namespace s = screen;
  using namespace opxy::draw;
  const opxy::i32 a = angle_of(state, knob(input.slots()[kDriftSlot])), color = knob(input.slots()[kColorSlot]);
  const opxy::i32 x = (side ? 2 * s::centre_x - s::middle_x : s::middle_x) * unit, y = s::middle_y * unit;
  const opxy::draw::Turn way = rotation(side && a ? 3600 - a : a), left = rotation(a), back = rotation(side ? a * 3 % 3600 : (3600 - a) * 3 % 3600);
  const opxy::u32 shade = color < 1000 ? 0 : 1 + static_cast<opxy::u32>(color * (static_cast<opxy::i32>(s::shades) - 1) >> 15);
  for (unsigned i = 0; i < s::parts; ++i) {
    const unsigned node = s::rigid + side * s::parts + i;
    const bool second = i == s::second_part[0] || i == s::second_part[1];
    if (second && !shade) { hide(frame, node); continue; }
    place(frame, node, x, y, unit, second ? shade : 0, second ? Paint::stroke : Paint::keep);
    turn(frame, node, way);
  }
  for (unsigned e = 0; e < 2; ++e) {
    const unsigned node = s::wave + 2 * side + e;
    place(frame, node, x, y, unit, 0, Paint::keep);
    turn(frame, node, way);
    const opxy::i32 hx = (s::heart_x * left.cos - s::heart_y * left.sin) >> 4, hy = (s::heart_x * left.sin + s::heart_y * left.cos) >> 4;
    const opxy::i32 dx = e ? -hx : hx;
    place(frame, s::flower + 2 * side + e, x + (side ? -dx : dx), y + (e ? -hy : hy), unit + state.energy / 4, 0, Paint::keep);
    turn(frame, s::flower + 2 * side + e, back);
  }
}

// A cable between a wheel and Clawd's hand, swinging as the wave does.
inline void cord(DisplayState& state, const opxy::SynthScreenInput& input, Frame& frame, unsigned side, unsigned model) {
  namespace s = screen;
  const opxy::i32 timbre = knob(input.slots()[kTimbreSlot]), live = (4096 + timbre / 3) * (256 + state.energy * 3 / 4) >> 10;       // Q10 px
  Frame::path_type& path = frame.paths[s::cord + side];
  for (unsigned k = 0; k < s::cord_points; ++k) {
    const opxy::i32 f = static_cast<opxy::i32>(k) * 1024 / static_cast<opxy::i32>(s::cord_points - 1);
    const opxy::i32 x = s::cord_at[k][0] * 64;
    const opxy::i32 y = s::cord_at[k][1] * 64 + ((tone(f * 80 - state.scroll * 2, model, timbre) * live >> 10) * wave(f * 32) >> 10);
    const opxy::i32 on = x - s::cord_x * opxy::draw::unit, top = (78 - s::cord_y) * opxy::draw::unit, low = (s::feet_y + 4 - s::cord_y) * opxy::draw::unit;
    const opxy::i32 at = opxy::draw::clamp(y - s::cord_y * opxy::draw::unit, top, low);
    path.points[k].x = path.points[s::samples - 1 - k].x = side ? -on : on;
    path.points[k].y = at - s::cord_half;
    path.points[s::samples - 1 - k].y = at + s::cord_half;
  }
  path.key = next_key(state);
  opxy::draw::place(frame, s::cord + side, (side ? 2 * s::centre_x - s::cord_x : s::cord_x) * opxy::draw::unit, s::cord_y * opxy::draw::unit, opxy::draw::unit, 0, opxy::draw::Paint::keep);
}

// What a note sets off: a light round the lace of both wheels, and one out along each cable.
inline void struck(const DisplayState& state, Frame& frame, bool still) {
  namespace s = screen;
  using namespace opxy::draw;
  const opxy::i32 t = state.since_note;
  const bool on = !still && t < 400;
  for (unsigned side = 0; side < 2; ++side) {
    if (!on) { hide(frame, s::light + side); hide(frame, s::light + 2 + side); continue; }
    const unsigned round = (static_cast<unsigned>(t) * 32 / 400 + 26) & 31;
    const opxy::i32 x = s::middle_x + s::rim[round][0], k = (400 - t) * (static_cast<opxy::i32>(s::cord_points) - 1) / 400;
    place(frame, s::light + side, (side ? 2 * s::centre_x - x : x) * unit, (s::middle_y + s::rim[round][1]) * unit, unit, 0, Paint::keep);
    const opxy::i32 along = s::cord_at[k][0] * 64;
    place(frame, s::light + 2 + side, side ? 2 * s::centre_x * unit - along : along, s::cord_at[k][1] * 64, unit, 0, Paint::keep);
  }
}

inline void display_reset(DisplayState& state) {
  state.model = 0;
  state.drawn = 0;
  state.page = 0;
  state.track = 0;
  state.since = kSettle;
}

inline void display(DisplayState& state, const opxy::SynthScreenInput& input, Frame& frame) {
  const opxy::i32 model = input.slots()[kModelSlot];
  unsigned index = model < 0 ? 0 : ((static_cast<unsigned>(model) >> 16) * kModels) >> 15;
  namespace s = screen;
  const bool fresh = !state.drawn || state.track != input.track().firmwareIndex();
  // The page being edited: page 2 once the first position shows an alternate.
  const unsigned page = input.shown(0) >= 4 ? 1 : 0;
  if (state.page && state.track == input.track().firmwareIndex() && state.page != page + 1 && !input.reducedMotion())
    state.since = 0;
  else if (state.since < kSettle)
    state.since += opxy::draw::clamp(input.elapsed(), 0, kSettle);
  if (input.reducedMotion() || state.since > kSettle) state.since = kSettle;
  state.page = page + 1;
  state.track = input.track().firmwareIndex();
  const unsigned left = state.since >= kSettle ? 0 : HalvingQ16(static_cast<unsigned>(state.since) * kOctavesPerQ10);
  // The edited page's row grows from grey and the other's shrinks, each in
  // place, and the bar moves between them. The bright text draws the row the
  // bar is nearer, so the two sets trade rows halfway through.
  const unsigned other = 1 - page, bright = left > (1u << 15) ? other : page;
  const opxy::i32 edited = kEditedTop[page], was = kGreyTop[page], grey = kGreyTop[other], from = kEditedTop[other];
  for (unsigned i = 0; i < kBarSteps; ++i)
    opxy::draw::place(frame, screen::header + i, i * kBarStep, between(edited, from, left), opxy::draw::unit, 0,
                      opxy::draw::Paint::keep);
  // The stock header's values too: covered on the device, shown by previews
  // that draw the stock header over the artwork.
  for (unsigned i = 0; i < 4; ++i) caption(frame.header[i], sizeof(frame.header[i]), input.shown(i), input, index);
  for (unsigned row = 0; row < 2; ++row) {
    const bool growing = row == page;
    const opxy::i32 title_y = growing ? between(edited + kTitleY, was + kGreyY, left)
                                      : between(grey + kGreyY, from + kTitleY, left);
    const opxy::i32 value_y = growing ? between(edited + kValueY, was + kGreyY, left)
                                      : between(grey + kGreyY, from + kValueY, left);
    // The values' size as a fraction of the header's 20 px.
    const opxy::i32 size =
        growing ? between(opxy::draw::unit, kGrowScale, left) : between(kGrowScale, opxy::draw::unit, left);
    const unsigned titles = row == bright ? kTitleText : kGreyTitleText;
    const unsigned values = row == bright ? kValueText : kGreyValueText;
    const opxy::i32 scale = row == bright ? size : size * kShrinkScale >> 10;
    for (unsigned i = 0; i < 4; ++i) {
      const opxy::i32 x = i * kColumn;
      const unsigned slot = kPages[row][i];
      char value[opxy::draw::header_capacity];
      caption(value, sizeof(value), slot, input, index);
      char title[opxy::draw::text_capacity];
      opxy::draw::copy(title, sizeof(title), params::kTable[slot].label);
      for (char* ch = title; *ch; ++ch)
        if (*ch >= 'A' && *ch <= 'Z') *ch += 'a' - 'A';
      opxy::draw::text(frame, titles + i, x + kTitleX, title_y, opxy::draw::unit, title);
      opxy::draw::text(frame, values + i, x + kValueX, value_y, scale, value);
    }
  }
  // A note swells the waves and makes Clawd hop; the swell dies away in about a second.
  const bool still = input.reducedMotion();
  const opxy::i32 dt = fresh ? 0 : opxy::draw::clamp(input.elapsed(), 0, 205);
  const bool held = input.heldNotes() && input.heldNotes().value() > 0;
  if (fresh) {
    state.energy = 0;
    state.since_note = 4096;
  }
  state.since_note = opxy::draw::clamp(state.since_note + dt, 0, 4096);
  if (input.noteStarted() && !still) {
    state.energy = opxy::draw::unit;
    state.since_note = 0;
    state.lean.to(state.side ? opxy::draw::unit : -opxy::draw::unit);
    state.side = 1 - state.side;
  }
  if (still || fresh) state.lean = clawd::Lean(); else state.lean.step(dt);
  const bool moving = !still && (held || state.energy > 16);
  if (moving) {
    state.energy -= state.energy * dt / 717 + (state.energy && !held ? 1 : 0);
    if (state.energy < 0) state.energy = 0;
    state.scroll += dt * 25;   // a turn every 2.6 s
    state.shake += dt * 71;    // 0.9 s
    state.sway += dt * 38;     // 1.7 s
    state.clock += static_cast<unsigned>(dt);
  }
  // The controls that shape the waves, to see a turn of any of them.
  unsigned controls = index;
  for (unsigned slot = kTimbreSlot; slot <= kDriftSlot; ++slot)
    controls = controls * 31 + (static_cast<unsigned>(input.slots()[slot]) >> 21);
  if (moving || controls != state.controls) state.stale = 4;
  state.controls = controls;
  if (fresh) {
    for (unsigned side = 0; side < 2; ++side) {
      waves(state, input, frame, side, index);
      turned(state, input, frame, side);
      cord(state, input, frame, side, index);
    }
    state.stale = 0;
  } else if (state.stale) {
    // A quarter of the work a frame; four more frames once the last note has gone, so that all of it ends alike.
    const unsigned side = state.turn >> 1;
    if (state.turn & 1) {
      waves(state, input, frame, 1 - side, index);
      cord(state, input, frame, side, index);
    } else {
      waves(state, input, frame, side, index);
      turned(state, input, frame, side);
    }
    state.turn = (state.turn + 1) & 3;
    --state.stale;
  }
  struck(state, frame, still);
  // Clawd: a hop and a lean on the note, happy eyes for half a second after it, a blink now and then while it plays.
  const clawd::Pose body = clawd::pose(s::centre_x, s::feet_y, state.lean, still ? -1 : state.since_note);
  const bool blink = moving && state.clock % 3482 < 133;
  const bool happy = !still && state.since_note < 512 && !blink;
  opxy::draw::place(frame, s::body, body.x, body.y, opxy::draw::unit, 0, opxy::draw::Paint::keep);
  opxy::draw::turn(frame, s::body, body.turn);
  const unsigned shown = blink ? s::eye_shut : happy ? s::eye_happy : s::eye_open;
  for (unsigned eye = s::eye_open; eye <= s::eye_happy; eye += 2)
    for (unsigned k = 0; k < 2; ++k) {
      if (eye != shown) {
        opxy::draw::hide(frame, eye + k);
        continue;
      }
      // The eyes look the way Clawd leans: 2 px further across.
      opxy::draw::place(frame, eye + k, body.x + state.lean.amount * 2, body.y, opxy::draw::unit, 0, opxy::draw::Paint::keep);
      opxy::draw::turn(frame, eye + k, body.turn);
    }
  state.model = index + 1;
  state.drawn = 1;
}
}  // namespace macroosc
