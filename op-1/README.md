# Original OP-1

Synths, drum kits and a sequencer for the **original Teenage Engineering OP-1**, each with a Clawd screen. They are
plugin files for the [op1r](https://github.com/pcppcp/op1r) custom firmware, which adds a plugin loader to the OP-1.

The same instruments for the OP-1 Field and the OP-XY are in [the other folders](../README.md).

**Status: untested on a real OP-1.** Everything here passes its tests on a PC (sound, limits, screen drawing) and
builds for the OP-1's processor, but nobody has yet loaded these on a device or listened to them on one.

| Plugin | File | What it is |
| --- | --- | --- |
| clawd acid rain | `dist/clawd_acid_rain.op1p` | TB-303 voice with a sub, drive by pH, and accents and slides that come from the notes |
| clawd 808 bass | `dist/clawd_808_bass.op1p` | Long sine bass with pitch punch, drive and sub, two octaves under the keys |
| clawd 808 drums | `dist/clawd_808_drums.op1p` | 24-key synthesized drum kit, 808 manner, with cowbell and five presets |
| clawd 909 drums | `dist/clawd_909_drums.op1p` | 24-key synthesized drum kit, 909 manner, with five presets |
| clawd stretch | `dist/clawd_stretch.op1p` | Plays the slot's sample as a tempo-synced loop, stretched or repitched |
| clawd braids | `dist/clawd_braids.op1p` | One oscillator, eight models (not the 47-model Braids port of the Field version) |
| clawd acid seq | `dist/clawd_acid_seq.op1p` | Sequencer that makes 303-style lines with accents and slides and keeps one on every key |
| clawd delay | `dist/clawd_delay.op1p` | Effect: clean repeats in time with the tempo |
| clawd tape echo | `dist/clawd_tape_echo.op1p` | Effect: tape echo in time with the tempo, with repeats that darken and pitch slides |
| clawd spew | `dist/clawd_spew.op1p` | Effect: a glitch delay that jumps on the beat to a metallic ring or a stutter |

## Install

You need an original OP-1 running op1r (these were built against op1r 84). Installing op1r itself replaces the OP-1's
firmware: read [op1r's own instructions](https://github.com/pcppcp/op1r#readme) first. The bootloader is not touched,
so the stock firmware can be put back.

1. Download the `.op1p` files you want from [`dist/`](dist/).
2. Connect the OP-1 by USB and open the [op1r web patcher](https://pcppcp.github.io/op1r/web/) in Chrome or Edge.
3. Press **Connect OP-1**. In section 3, under **Own plugin files**, choose the `.op1p` files.
4. The OP-1 asks before anything changes: T1 restarts and applies, T2 cancels.
5. Synths: on a synth slot press **Shift + T1** and pick the engine by name. The sequencer: open the sequencer list and
   pick **clawd acid seq**. Effects: pick **clawd delay**, **clawd tape echo** or **clawd spew** in a sound's effect list or the master's.

Every name starts with **clawd**. Plugins installed before the new names count as other plugins: untick them in the web
patcher. Sounds saved with them stay tied to the old names.

### Sounds

Each synth and drum kit has five sounds in [`dist/presets/`](dist/presets/), one folder each: the same five, by name, as on the
OP-1 Field and the OP-XY. To install them, put the OP-1 in disk mode (**Shift + COM**, then **T3**) and copy the
folders you want into its `synth` folder. They show in the synth sound list after the OP-1 leaves disk mode. Install
the plugin first: a sound whose plugin is missing plays op1r's stock engine instead.

| Folder | Plugin | Sounds |
| --- | --- | --- |
| `clawd acid rain` | clawd acid rain | drizzle, bubble, glide, storm, sub drip |
| `clawd braids` | clawd braids | swarm, bell, fm bass, crushed, clouds (from its own eight models) |
| `clawd stretch` | clawd stretch | half speed, octave up, one shot, slice, back loop (load a recording first) |
| `clawd 808 bass` | clawd 808 bass | short thump, dirty, sub only, kick bass, endless |
| `drums808` | 808 drums | classic, boom, tight, electro, dusty |
| `drums909` | 909 drums | classic, warehouse, tight, rave, dub |

The drum kits are synth sounds here too, because the kits play from synth mode.

[`tools/make_presets.py`](tools/make_presets.py) writes them, in the file form op1r's own plugins use for theirs. They
have not been loaded on an OP-1.

To remove one, untick it in the web patcher. A plugin that locks the OP-1 at boot is skipped on the next boot (op1r).
Only install plugin files from people you trust: a plugin is program code with full access to the OP-1.

## The plugins

Knobs are blue, green, white, red. "Shift" means hold Shift and turn.

### clawd acid rain
![clawd acid rain](docs/screens/acidrain.png)

Cutoff, resonance, envelope mod, decay. Shift: wave (saw to square), sub (an octave down), pH (7.0 clean to 3.0
corroded). Accents and slides come from the notes, so there is nothing to set: a note at velocity 120 or more is accented,
and in mono play mode a note that starts while the last is held slides. acid seq plays both that way. The voice is op1r's blot (its saw
and its TB-303 filter after Open303).

### clawd 808 bass
![clawd 808 bass](docs/screens/bass808.png)

Punch, decay (0.15 to 20 s), drive, tone. Shift: punch time, click, sub. It plays two octaves under the keys: the lowest
F at octave 0 is 44 Hz. For slides use the OP-1's mono or legato play
mode.

### clawd 808 drums and clawd 909 drums
![clawd 808 drums](docs/screens/drums808.png)
![clawd 909 drums](docs/screens/drums909.png)

Played from **synth** mode: one drum per key, starting at the lowest F and repeating every two octaves. Tune, decay,
tone, snap. Closed hats cut open hats. The 808 has its cowbell on the fourteenth key. Its page shows all 15 pieces, and
Clawd dashes to the one you play and hits it. The quickest start is one of the five sounds in
[`dist/presets/`](dist/presets/), which have the right envelope. On a sound of your own, set full sustain and a long
release in the OP-1's envelope, or a short key press cuts the drum off. The key lists are at the top of
[`drums808.c`](plugins/drums808/drums808.c) and [`drums909.c`](plugins/drums909/drums909.c).

### clawd stretch
![clawd stretch](docs/screens/timestretch.png)

Start, end, pitch (plus or minus 24 semitones), the recording's own tempo (40 to 240 bpm). Shift: loop / once,
reverse, repitch / stretch. Press red for the sample browser. Record the sample with the stock sampler on the same
slot, then choose this engine. The A key plays the recording at its own pitch. The waveform on screen is drawn from
the firmware's own peak data for the recording.

### clawd braids
![clawd braids](docs/screens/macroosc.png)

Model, timbre, color, tone. Models: saw sq, super, sync, fold, fm, vowel, pluck, noise. What timbre and color do in
each model is listed at the top of [`macroosc.c`](plugins/macroosc/macroosc.c). Clawd is patched with cables to two
turning wheels of paisleys, after the art printed on Mutable Instruments' Braids module. The model shapes the wave that
runs round inside them, timbre raises its overtones, color adds a second wave and tone lights the lace.

### clawd acid seq
![clawd acid seq](docs/screens/acidseq.png)

It works like the OP-1's finger sequencer: **each of the 24 keys holds a line of its own**. Hold a key and its line
plays. Press another key and the line changes to that key's; let it go with the first still down and the first is
back; let go of every key and it stops. A new unit has a different line on every key.

- **Red encoder press**: a new line in the chosen key.
- **White encoder press**: the line this key had before, up to five back.
- **Blue encoder press**: undo your last change, up to five back. With **shift**: a new line in every key.
- **Green encoder press**: the next page.
- **Shift + a key**: choose that key for the knobs without playing it (with play set to latch, it stops the line).

| Page | Blue | Green | White | Red |
|---|---|---|---|---|
| **make** (the chosen key's own) | type 1 to 64 | density 0 to 100 % | steps 1 to 64 | octaves |
| **feel** | accent: how many (50 is the type's own) | slide: how many (50 is the type's own) | gate 10 to 200 % | swing: 50 straight, lower late, higher early |
| **play** | root: C to B, or "key" for the note of the key held | transpose | rate | scale |
| **keys** | change: step, bar or start | auto: a new line every 1, 2, 4 or 8 bars | play: hold or latch | line 1 to 99: the chosen key's |

| Types | Family | What it does |
|---|---|---|
| 1 to 8 | free | wanders over the scale, freest at 1 |
| 9 to 16 | acid | more and more classic acid |
| 17 to 24 | pulse | stays on the root, with a turn at the end of each bar |
| 25 to 32 | jump | root and fifth, thrown between octaves |
| 33 to 40 | climb | runs up or down the scale |
| 41 to 48 | arp | chord tones; every second bar moves to another chord |
| 49 to 56 | riff | a short figure repeated, with a note changed now and then |
| 57 to 64 | call | half a bar asks, the other half answers |

From 17 on, the eight types of a family differ in rhythm and in how many steps their figure takes to come round. At
50 % density such a type plays exactly its rhythm; more fills the gaps.

**Change** says when another key's line takes over: on the next step at the same place in the bar, when the line
playing ends its round, or on the next step from its first step. The keys choose lines, so they no longer sound
their own notes or set the root unless root is "key". The screen shows a map of the chosen key's whole
line along the top, up to 64 steps, over the line close up, which goes past Clawd as it plays; a dashed post stands
where the line begins. The top right names the chosen key, and the key playing when it is another. Accented notes are sent at full velocity and slides are
tied notes, so with acid rain they come out as 303 accents and slides. Settings and lines are not saved
across a restart; a line is fixed by its number, so it can be dialled in again. The numbers give other lines than in the first version,
which had one kind of line: they now come from the same generator as on the OP-1 Field and the OP-XY.

## The effects

Three effects in time with the OP-1's tempo (its beat clock; 120 bpm before there is one). They work as a synth
effect, a drum effect and the master effect. The synth and drum effect buses are mono on the OP-1; the master is
stereo. Their sound code is [`common/fxcore.h`](common/fxcore.h), shared with the OP-1 Field and OP-XY builds.

**Shift + the four knobs** on any of them: a send for each of tape tracks 1 to 4, how much of the track goes into the
effect, 0 to 100 % (2 % a click, 100 to begin with). They work on the **master** effect. A track at 0 plays on dry. Hold
Shift to see them. op1r's FX2 SOURCE has to stand on MASTER, as it does out of the box. While a send is under 100 op1r
works out the tracks one by one, which costs 5 to 7 % of the CPU. Not yet tried on a unit. The last picture of each effect below is the page with Shift held.

### clawd delay
![clawd delay](docs/screens/syncdelay.png)

Time, feedback (to 95 %), spread, mix. Time steps through 1/32, 1/16t, 1/16, 1/8t, 1/16., 1/8, 1/4t, 1/8., 1/4, 1/4.,
1/2 (t triplet, . dotted), one a click. Spread only works on the master, where the repeats bounce left and right.
The longest time is 2 s on a synth or drum and 1 s on the master; a note length longer than that is halved.

Clawd shouts across a canyon when a sound comes in, and the walls light up and answer as the repeats sound, dimmer by
the feedback. On the master, spread sets how far apart the walls stand.

### clawd tape echo
![clawd tape echo](docs/screens/tapeecho.png)

Time, feedback (to 98 %), tone, mix. Each repeat passes the tone filter (low: darker, high: thinner) and a soft clip.
Turning time slides the pitch like a tape machine, and the speed wanders a little by itself.

One strand of tape leaves the machine at the bottom, runs along the floor and up over Clawd, who feeds it back in at the
top in loops. The loops grow, shrink and change shape by themselves, and a sound that comes through blows them open. Each
sound rides the tape round in the time the echo takes, and again for each repeat, dimmer. Time takes Clawd further from the
machine, feedback adds loops, and tone colours the tape: dark green, green, or thin blue.

### clawd spew
![clawd spew](docs/screens/spew.png)

Chaos, feedback, rate, mix. The rate has 15 steps, one a click: 1/1, 1/2, 1/4, 1/8., 1/8, 1/16., 1/8t, 1/16, 1/32.,
1/16t, 1/32, 1/32t, 1/64, 1/64t, 1/128. After the punch-in effect in the ACD-TRP app: a short feedback delay
that jumps on every step to a metallic ring or a stutter of a 32nd or 16th note. **Press the blue knob** to release
it (the tail rings out) and again to punch it back in. The steps follow the OP-1's beat clock, and
while the tape plays a whole bar steps on the bar, counted from the tape's start. What changed from the
app is listed at the top of [`spew.c`](plugins/spew/spew.c).

A big Clawd, side on, spews what the effect does out of its mouth, open as wide as the sound is loud: blocks for a
stutter, sparks for a ring. Some of the blocks and the small Clawds among them teleport, and a small Clawd's landing
sends frames rushing out behind it all. With all four knobs past three quarters the picture tears.

## Build it yourself

```
python3 build.py fetch      # gets the op1r plugin kit at the version in op1r.json
python3 build.py check      # PC tests; writes sounds (WAV) and screen pictures (PNG) to out/check/
tools/build-toolchain.sh    # once, about 20 minutes: the Blackfin compiler, into ~/bfin
python3 build.py build      # the plugin files, into out/plugins/
```

Needs Linux with Python 3, gcc, and `pip install pyelftools pycairo numpy`. GitHub Actions runs the same steps.
[`tools/film.py`](tools/film.py) films the pages into the GIFs of the web page.

## Licence and credits

GPL-3.0-or-later with the OP-1 firmware permission, as op1r (see [LICENSE](LICENSE) and [NOTICE](NOTICE)). op1r and
its plugin kit are by pcppcp and contributors. Not affiliated with Teenage Engineering.
