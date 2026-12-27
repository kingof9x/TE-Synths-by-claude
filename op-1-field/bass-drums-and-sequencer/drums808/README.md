# clawd 808 drums for the OP-1 Field

A drum kit for the OP-1 Field that makes its sounds from scratch: kicks, snares, claps, toms, congas, rimshot, claves, maracas, cowbell, hats and cymbals. All 24 drum keys play a different sound, modelled on the circuits of the classic 1980s analog drum machine. It plays no recordings: every sound is calculated as you play.

It's an add-on ("pack") for [open-field](https://github.com/LaP0573/open-field), the community firmware extension for the OP-1 Field (OS 1.7.3).

> **Status: built, not tested on an OP-1 Field.** The `clawd 808 drums.pack` file below was built on a computer, and the sound code passed every computer test (see [What was tested](#what-was-tested)). Nobody has run it on a device yet, and a computer build doesn't prove it works on the hardware. Read [Trying it on your OP-1 Field](#trying-it-on-your-op-1-field) before you copy it over.

## What you get

- An engine called **clawd 808 drums** in the drum engine list, next to the drum sampler and dbox.
- 24 sounds, one per key (table below), including long, normal, short and punchy kicks, three snares and two claps.
- Each key's own knobs shape its sound: **tune**, **decay**, **tone**, and **snappy** (snares and claps) or **attack** (everything else). Gain and pan work as usual.
- **Velocity is the accent.** Harder hits are louder, the way the accent works on the original machine. With velocity off, every hit is full accent.
- **A closed hat cuts off a ringing open hat** on the same drum sound, like on the original.
- A T1 page that shows the sound you last played and its four settings.

## The key map

Key 1 is the leftmost key on the OP-1 keyboard (F); key 24 is the rightmost (E). The page shows the key number of the last key you played.

| Key | Note | Sound | What it is |
| --- | --- | --- | --- |
| 1 | F | kick long | Deep kick with a long boom (about 1.5 s) |
| 2 | F# | kick | The classic kick (about 0.6 s) |
| 3 | G | kick short | Tight kick (about 0.2 s) |
| 4 | G# | kick punch | Higher kick with a stronger pitch drop and click |
| 5 | A | snare | The classic snare: two tones under bright noise |
| 6 | A# | snare low | Lower, fatter snare |
| 7 | B | snare snap | Higher snare with more noise ("snappy") |
| 8 | C | rimshot | Short, knocky ping |
| 9 | C# | clap | Clap: a few quick bursts, then a short room-like tail |
| 10 | D | clap dry | Clap with a shorter tail |
| 11 | D# | claves | Short, high wooden click |
| 12 | E | maracas | Short shaker |
| 13 | F | tom low | Low tom |
| 14 | F# | tom mid | Mid tom |
| 15 | G | tom high | High tom |
| 16 | G# | conga low | Low conga |
| 17 | A | conga mid | Mid conga |
| 18 | A# | conga high | High conga |
| 19 | B | cowbell | The classic two-tone cowbell |
| 20 | C | closed hat | Closed hi-hat (cuts the open hat) |
| 21 | C# | pedal hat | Slightly longer closed hat (also cuts the open hat) |
| 22 | D | open hat | Open hi-hat (cut by keys 20 and 21) |
| 23 | D# | cymbal | Long cymbal |
| 24 | E | cymbal short | Shorter, brighter cymbal |

## How to use it

1. In drum mode, pick a drum sound that uses the **drum sampler** (any kit). If it uses dbox, switch it to a drum sampler kit first.
2. Hold **shift** and press **T1** to open the engine list, and pick **clawd 808 drums**. The list is alphabetical, so it's near the top.
3. Play the keys. Press **T1** to see the page.

The drum sound keeps its kit underneath, unheard while clawd 808 drums plays it. The drum sound's effect (T3), LFO (T4), level, sequencers and MIDI all work as normal.

### The knobs

clawd 808 drums doesn't add knobs of its own. It reuses each key's own settings, the ones the drum sampler's page sets for the key you last pressed, and gives them new jobs:

| Drum sampler setting | In clawd 808 drums | Middle of the knob (shows 50 on the page) |
| --- | --- | --- |
| pitch | **tune**: up to 2 octaves down or up (the page shows semitones) | No change |
| start | **decay**: from about a sixth as long to about six times as long | The classic length |
| end | **tone**: brighter or darker. On kicks and toms this is how far the pitch drops; on snares, hats, cymbal, clap, cowbell and maracas it moves the filter; on the rimshot it balances its two tones | The classic tone |
| fade | **snappy** on snares (noise level) and claps (tail level); **attack** on the rest (the click at the start, or how quickly maracas fade in) | The classic amount |
| gain | volume (middle = normal, full = twice as loud) | Normal |
| pan | left/right | Centre |

**Important: settings start wherever your kit left them.** "Start" and "end" are a kit's slice points, so each key begins with whatever decay and tone its slice gave it. For the classic sound, turn each key's start and end to the middle (the page shows **50**). Once you save the sound, your settings are kept.

The page shows Clawd at a drum kit: the piece you strike lights up, and a strip marks which of the 24 keys it was. Below are tune, decay, tone and snappy/attack. The values update while a key is sounding.

![The clawd 808 drums page](../docs/screens/drums808.gif)

### What the play modes do

All sounds play out fully once struck (like "one shot"), whatever the key's play mode. The **group** play mode still works: keys set to "group" cut each other off, as on the drum sampler. Reverse and the loop/gate modes have no effect.

## Trying it on your OP-1 Field

Do this yourself. The pack is untested on hardware, so it might be silent, show "switched off", or be skipped. open-field's base switches off a misbehaving engine instead of crashing, but untested code always carries some risk. Keep your firmware backup.

1. You need open-field installed, with base **63 or later**.
2. Put the OP-1 Field in disk mode, copy **`clawd 808 drums.pack`** into the `packs` folder, leave disk mode and restart.
3. Follow [How to use it](#how-to-use-it).
4. To remove it, delete `clawd 808 drums.pack` from `packs` in disk mode and restart. A sound saved with clawd 808 drums then plays its kit again. Nothing is lost, and putting the pack back brings clawd 808 drums back.

Please report what happened: whether it appeared in the list, how it sounded, and any log lines that mention `clawd 808 drums`.

## What was tested

**On a computer only.** `tests/host_test.cpp` runs the exact sound code the pack runs, fed the way open-field feeds it. All 539 checks pass:

| Check | Result |
| --- | --- |
| Every key, soft and hard velocity: makes sound | All 48 pass. Hard hits peak between -12.3 and -5.8 dBFS; soft hits are 5 to 11 dB quieter |
| Every key, soft and hard: no clipping | All 48 pass (no sample reaches full scale) |
| Every key ends by itself (the engine says "done") | All pass, from 0.02 s (rimshot) to 1.76 s (long kick) with the knobs in the middle |
| Every key with decay, tone, fade and tune at their extremes (8 combinations) | All 192 end within 15 s, make sound and don't clip |
| Cowbell has both tones | 540 Hz and 800 Hz stand about 58 to 64 dB above the frequencies between and around them |
| Open hat cut by closed hat / pedal hat | Ends 2.9 ms after the closed hat (rings 498 ms when alone) |
| Open hat not cut by a closed hat on a different drum sound | Rings on |
| Open hat cut by the unit's own choke ("group" play mode) | Ends 2.9 ms later |
| A voice handed over without a note | Silent |
| The page | Shows the struck key's name, its tune and the right label |
| Pan full left | All sound on the left |

The test also writes a short demo beat (`out/beat.wav`, 2 bars at 120 BPM, 88.2 kHz stereo). `out/` isn't committed.

A separate stress run (30 hits of every combination of the knob ends and middles, not part of the test file) peaked at -0.4 dBFS at worst, on the clap and open hat with snappy/attack turned fully up. Gain turned past the middle on the loudest sounds can reach full scale and clip, like any loud sample would.

## What is not tested

Nothing has run on an OP-1 Field. Unknowns:

- Whether the engine shows up in the list, sounds, and survives saving and reloading a sound.
- **Processor cost** (see below). If the unit runs out of time, the base switches the engine off until the next restart, and the page shows "switched off".
- Whether the page looks right on the screen (position, size, colours).
- Whether the drum sampler's knob values reach the engine as described in open-field's documentation (pitch, start, end, fade, gain, pan), and what the drum sampler does if end is turned below start.
- How the velocity reads with velocity switched off on the unit. The engine treats "no velocity" as full accent, as open-field's own drum engine example does.

## Processor cost (the declared cycles)

open-field asks each engine to declare the most processor cycles one voice needs per block of 128 samples (maximum 40,000). **clawd 808 drums declares 36,000.** That figure is an estimate from the compiled code, not a measurement:

1. `build.py` keeps the compiler's Blackfin assembly and confirms the render calls no other function (no hidden division, 64-bit or floating-point helpers).
2. The inner loop of each sound type was counted, per sample: hats and cymbals 89 instructions (8 multiplies), toms 67 (11), kicks 67 (9), snares 68 (9), rimshot and claves 51 (8), cowbell 50 (6), clap 42 (7), maracas 38 (6). The left/right output stage adds 19 instructions (2 multiplies) per sample. Envelope updates and the sound-type switch add about 100 instructions every 8 samples.
3. Cautious estimate for the heaviest sound (hats): 1 cycle per instruction, 5 cycles per multiply, 4 for each loop jump, plus 25% for pipeline stalls: about 20,000 for the sound loop + 5,000 for the output stage + 1,600 for envelopes + 800 for setup + 2,000 for memory delays = **about 29,400 cycles**. If each multiply takes a single cycle (which this processor family may manage), it's about 18,000.
4. 36,000 is the cautious estimate plus about 20% headroom.

On the device, the base logs the real figures about every 17 seconds (`drum voices: 'clawd 808 drums' this period: ... most <m> ...`). If you try it, measure with a computer connected to the OP-1's USB audio, as open-field advises, because that raises the peak. Then set `cycles` in `recipe.json` to the measured peak plus about 11% and rebuild.

## How it works

All the maths is whole-number arithmetic, as open-field requires for the audio thread: no floating point, no division, no 64-bit multiply, no function calls, and about 260 bytes of stack. Each voice keeps 128 bytes of state.

- **Kicks, toms, congas**: a sine wave that dies away (the original's "bridged-T" circuit rings like this when it's struck), starting a little sharp and sliding down to pitch. Kicks and toms add a short click; toms add a little low noise.
- **Snares**: two sine tones (about 180 and 330 Hz on the classic snare) under noise that is lowpassed near 10 kHz and highpassed. Snappy sets the noise level.
- **Clap**: noise through a bandpass around 1.1 kHz, sent out as four quick bursts about 11 ms apart, followed by a longer tail like a small room.
- **Rimshot and claves**: very short sine "pings" (rimshot 455 + 1,667 Hz, claves 2.5 kHz).
- **Maracas**: high noise through a wide bandpass, a quick fade-in and a short decay.
- **Cowbell**: two square waves at about 540 and 800 Hz through a bandpass near 900 Hz, with a two-stage decay (a quick drop, then a longer ring).
- **Hats and cymbals**: six square waves at odd, unrelated pitches (about 205, 304, 370, 523, 540 and 800 Hz) through a bandpass and a highpass, which gives the metallic sizzle. Hats and cymbals differ in filter settings and decay.
- **Envelopes** are worked out every 8 samples with an exact exponential fall and smoothed in between.
- **Choke**: the closed and pedal hats count their strikes on each drum sound. An open hat that sees a new strike fades out in about 3 ms (no click).

## Files

| File | What it is |
| --- | --- |
| `clawd 808 drums.pack` | The built pack: copy this onto the OP-1 Field |
| `drums808.cpp` | The engine and its page (the only source code) |
| `recipe.json` | The pack's description for open-field's build tool (name, engine, declared cycles, memory) |
| `drums808_card.s` | Generated from `recipe.json` by open-field's tool. Don't edit it by hand |
| `build.py` | Builds the pack with open-field's tools (see below) |
| `tests/host_test.cpp` | The computer test |
| `NOTICE` | License and credits |

## Building it yourself

You need Python 3 and a copy of open-field with its Blackfin toolchain (open-field's `docs/build.md`: clone [open-xy](https://github.com/etcetc000/open-xy) into the open-field folder and run `python open-xy/sdk.py toolchain fetch`). Then, from this repository's root:

```bash
python -I drums808/build.py --open-field <path to your open-field folder>
```

open-field's tool only builds from inside its own folder, so `build.py` makes a temporary copy of your open-field folder, builds there, and deletes the copy. Your open-field folder isn't changed. It writes `clawd 808 drums.pack` and `drums808_card.s` here, and checks that the render calls nothing.

The build is repeatable: the same sources and toolchain give the same file. The pack in this folder was built against open-field `479225b` with open-xy's toolchain at `f10f6bd`. It is 15,460 bytes, SHA-256 `8e1ee75a5dea2c49381dd13d045759316f88841840e1be1727191dd637bacfcd`.

## Running the computer test

Any 32-bit C++ compiler works (open-field's header expects 32-bit pointers). With [zig](https://ziglang.org/), from this folder:

```bash
zig c++ -target x86-windows-gnu -std=c++11 -O2 -DOP1F_HOST -I <open-field>/module -o tests/host_test.exe tests/host_test.cpp
tests/host_test.exe out/beat.wav
```

On Linux, `g++ -m32 -std=c++11 -O2 -DOP1F_HOST -I <open-field>/module -o tests/host_test tests/host_test.cpp` works the same way. Make the `out` folder first. The test prints a table of every key and ends with `539 of 539 checks passed`.

## License

MIT. See `NOTICE`. Written from scratch. It contains no samples, no firmware, and nothing from Teenage Engineering.
