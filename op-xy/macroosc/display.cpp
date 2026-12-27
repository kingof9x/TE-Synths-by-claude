// Braids, literally. Clawd stands in the middle with a braid of three strands
// running out each side. Timbre opens the strands, color twists them, fm depth
// shakes them at the fm ratio, and drift sways them. Bits and rate turn them
// into steps. A note makes them swing and Clawd hop and lean, one way then the
// other (clawd_motion.h); nothing moves at rest.
// The model's code is written large over Clawd.
//
// The strands are six outlines (tools/make_panel.py). Reshaping one redraws the
// whole outline, so while a note sounds only one braid is reshaped a frame.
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
// How wide a caption draws, in 1/32 of its size: narrow letters, wide ones and the rest.
inline opxy::i32 width(const char* text) {
  opxy::i32 total = 0;
  for (; *text; ++text) {
    const char c = *text;
    total += c == 'f' || c == 'i' || c == 'j' || c == 'l' || c == 't' || c == '1' || c == '*' ? 9
           : c == 'm' || c == 'w' ? 26 : 17;
  }
  return total;
}
// 65536 / n, for stepping a height to whole steps of n px without dividing.
const unsigned kInverse[13] = {0, 65536, 32768, 21846, 16384, 13108, 10923, 9363, 8192, 7282, 6554, 5958, 5462};

// One braid's three strands, reshaped: `side` 0 is the left one.
inline void braid(DisplayState& state, const opxy::SynthScreenInput& input, Frame& frame, unsigned side) {
  namespace s = screen;
  const opxy::i32 timbre = knob(input.slots()[kTimbreSlot]), color = knob(input.slots()[kColorSlot]);
  const opxy::i32 depth = knob(input.slots()[kDepthSlot]), drift = knob(input.slots()[kDriftSlot]);
  const opxy::i32 ratio = static_cast<opxy::i32>(RatioQ16FromParameter(input.slots()[kRatioSlot]) >> 6);  // Q10, 0.5 to 8
  const opxy::i32 amp = 6 + (timbre * 20 >> 15);                    // px
  const opxy::i32 twists = 1229 + (color * 3482 >> 15);             // turns along the braid, Q10: 1.2 to 4.6
  const opxy::i32 live = 461 + (state.energy * 563 >> 10);          // a note swings it wider, Q10
  // Rate holds a height over 1 to 8 points; bits step it by up to 12 px.
  const unsigned hold = 1 + static_cast<unsigned>((32767 - knob(input.slots()[kRateSlot])) * 7 >> 15);
  const unsigned bits = BitsFromParameter(input.slots()[kBitsSlot]);
  const unsigned step = bits >= 14 ? 0 : 14 - bits;                 // px
  const opxy::i32 sign = side ? 1 : -1;
  for (unsigned i = 0; i < 3; ++i) {
    Frame::path_type& path = frame.paths[s::strand + side * 3 + i];
    opxy::i32 y = 0;
    for (unsigned k = 0; k < s::samples; ++k) {
      if (k % hold == 0) {
        const opxy::i32 f = static_cast<opxy::i32>(k) * 1024 / static_cast<opxy::i32>(s::samples - 1);  // along the braid, Q10
        const opxy::i32 shake = depth * wave((f * ratio >> 4) - state.shake) >> 10;      // turns Q16, up to half
        const opxy::i32 sway = (drift * wave(f * 151 + state.sway) >> 10) * 358 >> 10;   // up to 0.35 turns
        const opxy::i32 phase = (f * twists >> 4) - state.scroll + shake + sway + static_cast<opxy::i32>(i) * 21845;
        const opxy::i32 open = f * 6 + 358 > 1024 ? 1024 : f * 6 + 358;                  // the strands leave Clawd together
        y = wave(phase) * amp;                                                           // Q10 px
        y = (y >> 4) * open >> 6;
        y = (y >> 4) * live >> 6;
        y = (y >> 4) * (1024 - (f * 358 >> 10)) >> 6;
        y += f * 8;
        if (step) y = static_cast<opxy::i32>(((y >> 6) + static_cast<opxy::i32>(step) * 8) * static_cast<opxy::i32>(kInverse[step]) >> 20) * static_cast<opxy::i32>(step) * 1024;
      }
      // Drawn at half size: out along the top edge, back along the bottom.
      const opxy::i32 x = sign * (static_cast<opxy::i32>(k) * (s::braid_length * 512) / static_cast<opxy::i32>(s::samples - 1) - s::braid_length * 256);
      path.points[k].x = x;
      path.points[k].y = y / 2 - s::strand_half;
      path.points[2 * s::samples - 1 - k].x = x;
      path.points[2 * s::samples - 1 - k].y = y / 2 + s::strand_half;
    }
    path.key = ++state.key ? state.key : ++state.key;
    opxy::draw::place(frame, s::strand + side * 3 + i, (s::centre_x + sign * (s::braid_reach + s::braid_length / 2)) * opxy::draw::unit,
                      s::braid_y * opxy::draw::unit, 2 * opxy::draw::unit, 0, opxy::draw::Paint::keep);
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
  // The model's code, large and centred over Clawd.
  if (state.model != index + 1 || fresh) {
    const opxy::i32 x = s::centre_x * opxy::draw::unit - width(models[index].code) * s::name_size * 16;
    opxy::draw::text(frame, s::name_text, x, s::name_y * opxy::draw::unit, opxy::draw::unit, models[index].code);
    state.model = index + 1;
  }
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
  // A note swings the braids and dips Clawd; the swing dies away in about a second.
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
  // The controls that shape the strands, to see a turn of any of them.
  unsigned controls = 0;
  for (unsigned slot = kTimbreSlot; slot <= kDriftSlot; ++slot)
    controls = controls * 31 + (static_cast<unsigned>(input.slots()[slot]) >> 21);
  if (fresh || moving || controls != state.controls) state.stale = 3;
  state.controls = controls;
  if (fresh) {
    braid(state, input, frame, 0);
    braid(state, input, frame, 1);
    state.stale = 0;
  } else if (state.stale) {
    // One braid a frame, taking turns.
    unsigned side;
    if (state.stale == 3) {
      side = state.turn;
      state.stale = side ? 1 : 2;   // the other braid is still to do
      state.turn = 1 - state.turn;
    } else {
      side = state.stale == 1 ? 0 : 1;
      state.stale = 0;
    }
    braid(state, input, frame, side);
  }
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
      // The eyes look the way Clawd leans: 3 px further across.
      opxy::draw::place(frame, eye + k, body.x + state.lean.amount * 3, body.y, opxy::draw::unit, 0, opxy::draw::Paint::keep);
      opxy::draw::turn(frame, eye + k, body.turn);
    }
  state.drawn = 1;
}
}  // namespace macroosc
