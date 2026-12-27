# clawd 808 drums for the OP-1 Field

A drum kit for the OP-1 Field that makes its sounds from scratch: kicks, snares, claps, toms, congas, rimshot, claves, maracas, cowbell, hats and cymbals. All 24 drum keys play a different sound, modelled on the circuits of the classic 1980s analog drum machine. It plays no recordings: every sound is calculated as you play.

It's an add-on ("pack") for [open-field](https://github.com/LaP0573/open-field), the community firmware extension for the OP-1 Field (OS 1.7.3).

> **Status: built, not tested on an OP-1 Field.** The `clawd 808 drums.pack` file below was built on a computer, and the sound code passed every computer test (see [What was tested](#what-was-tested)). Nobody has run it on a device yet, and a computer build doesn't prove it works on the hardware. Read [Trying it on your OP-1 Field](#trying-it-on-your-op-1-field) before you copy it over.

## What you get

- An engine called **clawd 808 drums** in the drum engine list, next to the drum sampler and dbox.
- 24 sounds, one per key (table below), including three kicks, two snares, two claps, four toms, three congas and the cowbell.
- Five kits built in: classic, boom, tight, electro and dusty.
- Each drum has its own **pitch**, **decay** and **tone**, and each kind of drum its own **snap**. Gain and pan work as usual.
- **Velocity is the accent.** Harder hits are louder, the way the accent works on the original machine. With velocity off, every hit is full accent.
- **A closed hat cuts off a ringing open hat** on the same drum sound, like on the original.
- A T1 page where Clawd plays the drum you play, with its four settings.

## The key map

Key 1 is the leftmost key on the OP-1 keyboard (F); key 24 is the rightmost (E). The page shows the key number of the last key you played.

| Key | Note | Sound | What it is |
| --- | --- | --- | --- |
| 1 | F | kick | The classic kick (about 0.6 s) |
| 2 | F# | long kick | Deep kick with a long boom |
| 3 | G | snare | The classic snare: two tones under bright noise |
| 4 | G# | rim shot | Short, knocky ping |
| 5 | A | tight snare | Higher snare with more noise |
| 6 | A# | clap | A few quick bursts, then a short room-like tail |
| 7 | B | low tom | Low tom |
| 8 | C | closed hat | Closed hi-hat (cuts the open hats) |
| 9 | C# | mid tom | Mid tom |
| 10 | D | open hat | Open hi-hat (cut by keys 8 and 20) |
| 11 | D# | high tom | High tom |
| 12 | E | cymbal | Long cymbal |
| 13 | F | low conga | Low conga |
| 14 | F# | cowbell | The classic two-tone cowbell |
| 15 | G | mid conga | Mid conga |
| 16 | G# | claves | Short, high wooden click |
| 17 | A | high conga | High conga |
| 18 | A# | maracas | Short shaker |
| 19 | B | hard kick | Higher kick with a stronger pitch drop and click |
| 20 | C | pedal hat | Slightly longer closed hat (also cuts the open hats) |
| 21 | C# | floor tom | A tom under the low tom |
| 22 | D | long open hat | A longer open hat (cut by keys 8 and 20) |
| 23 | D# | short clap | Clap with a shorter tail |
| 24 | E | short cymbal | Shorter, brighter cymbal |

The same drum sits on the same key on the original OP-1 and the OP-XY.

## How to use it

1. In drum mode, pick a drum sound that uses the **drum sampler** (any kit). If it uses dbox, switch it to a drum sampler kit first.
2. Hold **shift** and press **T1** to open the engine list, and pick **clawd 808 drums**. The list is alphabetical, so it's near the top.
3. Play the keys. Press **T1** to see the page.

The drum sound keeps its kit underneath, unheard while clawd 808 drums plays it. The drum sound's effect (T3), LFO (T4), level, sequencers and MIDI all work as normal.

### The knobs

With the page up:

| Knob | Turn | Shift + turn |
| --- | --- | --- |
| blue | pitch of the drum, up to two octaves each way (the drum sampler's own knob) | **kit**: one of the five |
| ochre | **decay** of the drum | **kit tune**, 12 semitones each way |
| grey | **tone** of the drum | |
| red | **snap** of its kind of drum (all kicks, all snares, all hats and so on) | |

The knobs set the drum you struck last, and the middle of each (50) is the designed sound. Tone is brightness, on kicks and toms how far the
pitch drops, and on the rim shot the balance of its two tones. Snap is the noise of snares, the tail of claps, the fade-in
of maracas and the click of the rest.

The five kits are classic, boom, tight, electro and dusty. Choosing one sets every decay, tone and snap and the kit tune.
Everything is saved with the drum sound. Gain and pan are the drum sampler's own, per key.

The kits are also ordinary drum sounds, in [`presets/clawd 808 drums`](<../presets/clawd 808 drums>), so that you can find
them in the sound browser: in disk mode, copy the folder into the unit's `drum` folder. Each picks this engine by itself, and
without the pack it plays as a normal kit, from a recording of the same preset. A pack can't add drum sounds by itself.

Changed in version 2: version 1 took decay, tone and snap from the drum sampler's start, end and fade. Those are the slices of
the kit underneath, so many drums came out too short or too dull to notice. They are the engine's own values now
(open-field's "more values"), which need base 65. The drums also moved to new keys.

The page shows Clawd at a drum kit: kick, snare, rim, clap, hat, three toms, three congas, cowbell, claves, maracas and cymbal. Clawd dashes to the piece you strike and the stick lands on it. A strip marks which of the 24 keys it was, and below are its name, pitch, decay, tone and snap.

![The clawd 808 drums page](../docs/screens/drums808.gif)

### What the play modes do

All sounds play out fully once struck (like "one shot"), whatever the key's play mode. The **group** play mode still works: keys set to "group" cut each other off, as on the drum sampler. Reverse and the loop/gate modes have no effect.

## Trying it on your OP-1 Field

Do this yourself. The pack is untested on hardware, so it might be silent, show "switched off", or be skipped. open-field's base switches off a misbehaving engine instead of crashing, but untested code always carries some risk. Keep your firmware backup.

1. You need open-field installed, with base **65 or later**.
2. Put the OP-1 Field in disk mode, copy **`clawd 808 drums.pack`** into the `packs` folder, leave disk mode and restart.
3. Follow [How to use it](#how-to-use-it).
4. To remove it, delete `clawd 808 drums.pack` from `packs` in disk mode and restart. A sound saved with clawd 808 drums then plays its kit again. Nothing is lost, and putting the pack back brings clawd 808 drums back.

Please report what happened: whether it appeared in the list, how it sounded, and any log lines that mention `clawd 808 drums`.

## What was tested

**On a computer only.** `tests/host_test.cpp` runs the exact sound code the pack runs, fed the way open-field feeds it. All 573 checks pass:

| Check | Result |
| --- | --- |
| Every key, soft and hard velocity: makes sound | All 48 pass. Hard hits peak between -13.4 and -5.9 dBFS; soft hits are 5 to 12 dB quieter |
| Every key, soft and hard: no clipping | All 48 pass (no sample reaches full scale) |
| Every key ends by itself (the engine says "done") | All pass, with the knobs in the middle |
| Every key with decay, tone, snap and tune at their extremes (8 combinations) | All 192 end within 15 s, make sound and don't clip |
| Cowbell has both tones | 540 Hz and 800 Hz stand about 58 to 64 dB above the frequencies between and around them |
| Open hat cut by closed hat / pedal hat | Ends 2.9 ms after the closed hat (rings 498 ms when alone) |
| Open hat not cut by a closed hat on a different drum sound | Rings on |
| Open hat cut by the unit's own choke ("group" play mode) | Ends 2.9 ms later |
| A voice handed over without a note | Silent |
| The page | Shows the struck key's name and values, at most 236 of the 900 paint calls allowed |
| Pan full left | All sound on the left |

The test also writes a short demo beat (`out/beat.wav`, 2 bars at 120 BPM, 88.2 kHz stereo). `out/` isn't committed.

A separate stress run (30 hits of every combination of the knob ends and middles, not part of the test file) peaked at -0.4 dBFS at worst, on the clap and open hat with snap turned fully up. Gain turned past the middle on the loudest sounds can reach full scale and clip, like any loud sample would.

## What is not tested

Nothing has run on an OP-1 Field. Unknowns:

- Whether the engine shows up in the list, sounds, and survives saving and reloading a sound.
- **Processor cost** (see below). If the unit runs out of time, the base switches the engine off until the next restart, and the page shows "switched off".
- Whether the page looks right on the screen (position, size, colours).
- Whether the engine's own values, the drum sampler's pitch, gain and pan, and the knobs behave as described in open-field's documentation, and whether the preset files load.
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
| `drums808.cpp` | The engine and its page (with `../common/`, the only source code) |
| `recipe.json` | The pack's description for open-field's build tool (name, engine, declared cycles, memory) |
| `drums808_card.s` | Generated from `recipe.json` by open-field's tool. Don't edit it by hand |
| `build.py` | Builds the pack with open-field's tools (see below) |
| `tests/host_test.cpp` | The computer test |
| `../common/drumpanel.h` | The knobs, values and kits, shared with 909 drums |
| `NOTICE` | License and credits |

## Building it yourself

You need Python 3 and a copy of open-field with its Blackfin toolchain (open-field's `docs/build.md`: clone [open-xy](https://github.com/etcetc000/open-xy) into the open-field folder and run `python open-xy/sdk.py toolchain fetch`). Then, from this repository's root:

```bash
python -I drums808/build.py --open-field <path to your open-field folder>
```

open-field's tool only builds from inside its own folder, so `build.py` makes a temporary copy of your open-field folder, builds there, and deletes the copy. Your open-field folder isn't changed. It writes `clawd 808 drums.pack` and `drums808_card.s` here, and checks that the render calls nothing.

The build is repeatable: the same sources and toolchain give the same file. The pack in this folder was built against open-field `479225b` with open-xy's toolchain at `f10f6bd`. It is 24,420 bytes, SHA-256 `f474f198cc6d51a6b51d17b77e7a5341c57b09aa174f971ef68ded7ff67b2761`.

## Running the computer test

Any 32-bit C++ compiler works (open-field's header expects 32-bit pointers). With [zig](https://ziglang.org/), from this folder:

```bash
zig c++ -target x86-windows-gnu -std=c++11 -O2 -DOP1F_HOST -I <open-field>/module -I ../common -o tests/host_test.exe tests/host_test.cpp
tests/host_test.exe out/beat.wav
```

On Linux, `g++ -m32 -std=c++11 -O2 -DOP1F_HOST -I <open-field>/module -I ../common -o tests/host_test tests/host_test.cpp` works the same way. Make the `out` folder first. The test prints a table of every key and ends with `573 of 573 checks passed`.

## License

MIT. See `NOTICE`. Written from scratch. It contains no samples, no firmware, and nothing from Teenage Engineering.
