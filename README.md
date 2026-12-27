# TE Synths by Claude

Synths, drum kits, a sequencer and effects for modded Teenage Engineering devices, all designed with Claude. Ten
instruments, each on the **OP-1 Field**, the **original OP-1** and the **OP-XY**, with Clawd on the screen.

### [Open the web page: pictures and downloads](https://kingof9x.github.io/TE-Synths-by-claude/)

> **Custom firmware can stop a device from starting and void its warranty. Use it at your own risk.** Everything here
> passes its tests on a computer. On a real OP-1 Field, the first versions of acid seq, sync delay, tape echo and spew
> loaded and played. The current versions, and everything else, have no confirmed run on a device yet.

**Contents:** [Install](#install) · [Synths](#synths) · [Drums](#drums) · [Sequencer](#sequencer) · [Effects](#effects) ·
[What is in this repository](#what-is-in-this-repository) · [Licences and credits](#licences-and-credits)

## Install

| Device | Custom firmware it needs | Where to install from | Files |
| --- | --- | --- | --- |
| [OP-1 Field](#op-1-field) | [open-field](https://github.com/LaP0573/open-field) on OS 1.7.3 | **[open-field install page](https://lap0573.github.io/open-field/)** | [All ten packs](docs/dl/clawd-op-1-field.zip) |
| [Original OP-1](#original-op-1) | [op1r](https://github.com/pcppcp/op1r#readme) | **[op1r web patcher](https://pcppcp.github.io/op1r/web/)** (Chrome or Edge) | [All ten plugins and sounds](docs/dl/clawd-original-op-1.zip) |
| [OP-XY](#op-xy) | Built with [Open-XY](https://github.com/etcetc000/open-xy) for OS 1.2.1 | **[Open-XY build guide](https://github.com/etcetc000/open-xy/blob/staging/docs/build.md)** | [All ten machine folders](docs/dl/clawd-op-xy-machines.zip) |

The [web page](https://kingof9x.github.io/TE-Synths-by-claude/) also has a zip for each instrument.

### OP-1 Field

1. Read [open-field](https://github.com/LaP0573/open-field)'s instructions, including how to go back to the stock firmware.
2. Connect the OP-1 Field and open the [open-field install page](https://lap0573.github.io/open-field/). It installs open-field too.
3. Add each `.pack` with **+**, install, and restart the unit.
4. Synths: **shift + T1** on a synth sound. Drums: **shift + T1** on a drum sound. Effects: **shift + T3**, or the
   master's effect. The sequencer is **clawd-acid-seq** in the synth sequencer list.
5. Each synth's five sounds are in the sound browser after one more restart, in a folder with the synth's name.

Every name starts with **clawd**. Packs from before the new names (`acidrain.pack`, `808 bass.pack` and so on) are other
packs to the unit: delete them from `packs/` in disk mode, or both versions show. Sounds and acid seq patterns saved with
the old packs stay tied to the old names.
5. The drum kits' presets: hold **shift** and turn the blue knob on the kit's page. They are also drum sounds: in disk
   mode, copy the folders from `presets` into the OP-1 Field's `drum` folder.

The effects' track sends need open-field base 71 or later, the drum kits base 65 and timestretch base 39.

### Original OP-1

1. Read [op1r's instructions](https://github.com/pcppcp/op1r#readme). Installing op1r replaces the firmware. The bootloader is not touched.
2. Connect the OP-1 by USB and open the [op1r web patcher](https://pcppcp.github.io/op1r/web/) in Chrome or Edge.
3. Press **Connect OP-1**. Under **Own plugin files**, choose the `.op1p` files. T1 on the OP-1 restarts and applies.
4. Synths and drums: **shift + T1** on a synth slot. Effects and acid seq are in their usual lists.
5. Sounds: in disk mode, copy the folders from `presets` into the OP-1's `synth` folder.

### OP-XY

There is no ready-made firmware file. Open-XY links machines into the stock OS copied from your own OP-XY, and that
file can't be shared, so the build runs on your computer.

1. Get the [Open-XY SDK](https://github.com/etcetc000/open-xy) and read its caveats.
2. Follow its [build guide](https://github.com/etcetc000/open-xy/blob/staging/docs/build.md): fetch the tools and copy `os.ldr` from your OP-XY.
3. Add the folders you want from [`op-xy/`](op-xy) as machines, build, and install the result.

Clawd Acid Rain and Clawd Braids keep the original machines' IDs, so build them in place of the originals.


## Synths

### clawd acid rain

A TB-303 style bass voice with a sub, drive and a pH control that corrodes the sound. Accents and slides come from the notes, as acid seq plays them. Clawd stands in the rain under a smiley umbrella.

| OP-1 Field | Original OP-1 | OP-XY |
| --- | --- | --- |
| <img src="docs/field/acidrain.gif" alt="clawd acid rain on the OP-1 Field" width="320"> | <img src="docs/og/acidrain.gif" alt="clawd acid rain on the Original OP-1" width="320"> | <img src="docs/xy/acidrain.gif" alt="clawd acid rain on the OP-XY" width="320"> |
| [Download](docs/dl/clawd-field-acidrain.zip) · [Code](op-1-field/synths-and-effects/acidrain) | [Download](docs/dl/clawd-og-acidrain.zip) · [Code](op-1/plugins/acidrain) | [Download](docs/dl/clawd-xy-acidrain.zip) · [Code](op-xy/acidrain) |

- **OP-1 Field:** A 303 voice (Open303, from Acid Rain for the OP-XY). Cutoff, resonance, envelope mod, decay. Shift gives wave, sub, pH and drive. Hard notes are accented and overlapping notes slide.
- **Original OP-1:** A 303 voice built on op1r's blot. Cutoff, resonance, envelope mod, decay. Shift gives wave, sub and pH from clean to corroded. Hard notes are accented and overlapping notes slide. Clawd stands in the rain under a smiley umbrella.
- **OP-XY:** The existing OP-XY Acid Rain with a new screen, louder, and with a new second page: wave, sub, pH and drive. Its presets are legato and velocity sensitive, so loud notes stand out and overlapping notes slide. Each note lands as rings on the water, and drive brings the storm.

### clawd braids

One oscillator with many models, from saws and FM to vowels and plucks. Clawd is patched with cables to two turning wheels of paisleys, after the art printed on the Mutable Instruments Braids module.

| OP-1 Field | Original OP-1 | OP-XY |
| --- | --- | --- |
| <img src="docs/field/macroosc.gif" alt="clawd braids on the OP-1 Field" width="320"> | <img src="docs/og/macroosc.gif" alt="clawd braids on the Original OP-1" width="320"> | <img src="docs/xy/macroosc.gif" alt="clawd braids on the OP-XY" width="320"> |
| [Download](docs/dl/clawd-field-macroosc.zip) · [Code](op-1-field/synths-and-effects/macroosc) | [Download](docs/dl/clawd-og-macroosc.zip) · [Code](op-1/plugins/macroosc) | [Download](docs/dl/clawd-xy-macroosc.zip) · [Code](op-xy/macroosc) |

- **OP-1 Field:** 47 synthesis models based on Braids by Emilie Gillet, plus FM, bits, rate and drift. Clawd is patched with cables to two turning wheels of paisleys, drawn after the Braids panel, and the sound's wave runs round inside them.
- **Original OP-1:** A new oscillator with eight models: saw sq, super, sync, fold, fm, vowel, pluck, noise. It is our own, not a port of Braids like the other two. Model, timbre, color, tone. Clawd is patched with cables to two turning wheels of paisleys, drawn after the Braids panel, with the wave running round inside them.
- **OP-XY:** The existing OP-XY Macro Osc (Braids) with a new screen: Clawd patched with cables to two turning wheels of paisleys, after the Braids panel. Timbre raises the wave's overtones, color adds a second wave, FM shakes it.

### clawd stretch

Plays a recording as a loop that follows the tempo, stretched or repitched. Clawd holds the start and end of the waveform.

| OP-1 Field | Original OP-1 | OP-XY |
| --- | --- | --- |
| <img src="docs/field/timestretch.gif" alt="clawd stretch on the OP-1 Field" width="320"> | <img src="docs/og/timestretch.png" alt="clawd stretch on the Original OP-1" width="320"> | <img src="docs/xy/timestretch.gif" alt="clawd stretch on the OP-XY" width="320"> |
| [Download](docs/dl/clawd-field-timestretch.zip) · [Code](op-1-field/synths-and-effects/timestretch) | [Download](docs/dl/clawd-og-timestretch.zip) · [Code](op-1/plugins/timestretch) | [Download](docs/dl/clawd-xy-timestretch.zip) · [Code](op-xy/stretch) |

- **OP-1 Field:** Plays a clip lifted from the tape, like a tape or stretched to the project tempo. The outline is the true minimum and maximum of the sample in each of 432 columns.
- **Original OP-1:** Plays the slot's sample as a tempo-synced loop, stretched or repitched. Start, end, pitch, the sample's own tempo. The waveform is drawn from the firmware's peak data for the recording.
- **OP-XY:** A new engine on the single sampler, because the stock Timestretch sits on the drum sampler, whose page a machine can't draw on. Start, end, pitch, tempo, then play, reverse, mode. No play line: a screen can't see the voice position.

### clawd 808 bass

A long sine bass with a pitch punch, drive and a tail that can ring for seconds. Clawd jumps on every note.

| OP-1 Field | Original OP-1 | OP-XY |
| --- | --- | --- |
| <img src="docs/field/bass808.gif" alt="clawd 808 bass on the OP-1 Field" width="320"> | <img src="docs/og/bass808.gif" alt="clawd 808 bass on the Original OP-1" width="320"> | <img src="docs/xy/bass808.gif" alt="clawd 808 bass on the OP-XY" width="320"> |
| [Download](docs/dl/clawd-field-bass808.zip) · [Code](op-1-field/bass-drums-and-sequencer/bass808) | [Download](docs/dl/clawd-og-bass808.zip) · [Code](op-1/plugins/bass808) | [Download](docs/dl/clawd-xy-bass808.zip) · [Code](op-xy/bass808) |

- **OP-1 Field:** A melodic sine bass, two octaves under the keys. Clawd stands on a speaker and jumps on each note.
- **Original OP-1:** A long sine bass with a pitch punch. Punch, decay (0.15 to 20 s), drive, tone. Shift: punch time, click, sub. Plays two octaves under the keys. Clawd jumps on each note.
- **OP-XY:** The same sound code as the OP-1 plugin at the OP-XY's sample rate, eight notes at once, two octaves under the keys. Punch, time, decay, drive, then tone, click, sub, hold. Punch sets how high Clawd jumps.


## Drums

### clawd 808 drums

24 synthesized 808-style drums, one on each key, with no samples and five presets. The same drum is on the same key on every device. Clawd hits the drum you play.

| OP-1 Field | Original OP-1 | OP-XY |
| --- | --- | --- |
| <img src="docs/field/drums808.gif" alt="clawd 808 drums on the OP-1 Field" width="320"> | <img src="docs/og/drums808.gif" alt="clawd 808 drums on the Original OP-1" width="320"> | <img src="docs/xy/drums808.gif" alt="clawd 808 drums on the OP-XY" width="320"> |
| [Download](docs/dl/clawd-field-drums808.zip) · [Code](op-1-field/bass-drums-and-sequencer/drums808) | [Download](docs/dl/clawd-og-drums808.zip) · [Code](op-1/plugins/drums808) | [Download](docs/dl/clawd-xy-drums808.zip) · [Code](op-xy/drums808) |

- **OP-1 Field:** A synthesized drum engine, one sound a key, with its own decay, tone and snap. Five kits: hold shift and turn blue, or copy the drum sounds from the presets folder. Clawd dashes to the drum you play.
- **Original OP-1:** 24 synthesized drums, one per key, played from synth mode. Tune, decay, tone, snap. Closed hats cut open hats. Five kits in the presets folder, which also have the long envelope a drum needs in synth mode.
- **OP-XY:** 24 synthesized sounds on 24 keys, no samples. Five presets. Each key keeps its own tune, decay, tone and snap. Hats and cymbals are three times louder than in the OP-1 plugin.

### clawd 909 drums

24 synthesized 909-style drums, one on each key, with no samples and five presets. Clawd DJs for a crowd.

| OP-1 Field | Original OP-1 | OP-XY |
| --- | --- | --- |
| <img src="docs/field/drums909.gif" alt="clawd 909 drums on the OP-1 Field" width="320"> | <img src="docs/og/drums909.gif" alt="clawd 909 drums on the Original OP-1" width="320"> | <img src="docs/xy/drums909.gif" alt="clawd 909 drums on the OP-XY" width="320"> |
| [Download](docs/dl/clawd-field-drums909.zip) · [Code](op-1-field/bass-drums-and-sequencer/drums909) | [Download](docs/dl/clawd-og-drums909.zip) · [Code](op-1/plugins/drums909) | [Download](docs/dl/clawd-xy-drums909.zip) · [Code](op-xy/drums909) |

- **OP-1 Field:** A synthesized 909-style drum engine, one drum a key, with its own decay, tone and snap. Five kits: hold shift and turn blue, or copy the drum sounds from the presets folder. Club scene with lasers.
- **Original OP-1:** 24 synthesized drums in the 909 manner, one per key, played from synth mode. Tune, decay, tone, snap. Five kits in the presets folder.
- **OP-XY:** 24 synthesized sounds in the 909 manner, with five presets. Clawd behind a 909 between two speaker stacks. The kick makes Clawd and the crowd jump.


## Sequencer

### clawd acid seq

Makes 303-style lines of up to 64 steps, in 64 types, and keeps a different one on every key. Hold a key to play its line. Press the knobs for a new line, the one before, or to undo. Clawd runs along the notes.

| OP-1 Field | Original OP-1 | OP-XY |
| --- | --- | --- |
| <img src="docs/field/acidseq.gif" alt="clawd acid seq on the OP-1 Field" width="320"> | <img src="docs/og/acidseq.gif" alt="clawd acid seq on the Original OP-1" width="320"> | <img src="docs/xy/acidseq.gif" alt="clawd acid seq on the OP-XY" width="320"> |
| [Download](docs/dl/clawd-field-acidseq.zip) · [Code](op-1-field/bass-drums-and-sequencer/seq) | [Download](docs/dl/clawd-og-acidseq.zip) · [Code](op-1/plugins/acidseq) | [Download](docs/dl/clawd-xy-acidseq.zip) · [Code](op-xy/acidseq) |

- **OP-1 Field:** A pattern on every one of the 24 keys. Hold a key to play its pattern, press another to change at the next step, bar or pattern start. Root is a knob or follows the key. Shift + key picks a key for the knobs without playing it. Press red for a new pattern, grey for the one before it, blue to undo, five steps back each. Shift + blue fills every key. Up to 64 steps, 64 types of line in eight families, density in percent, swing around 50 like the OP-1's own.
- **Original OP-1:** Works like the finger sequencer: each of the 24 keys holds its own generated line, numbered 1 to 99. Hold a key and its line plays, press another to switch, let go to fall back. Press red for a new line, white for the one before it, blue to undo, five steps back each. Shift + blue makes new lines in every key. Up to 64 steps, 64 types of line in eight families, density in percent, swing around 50. Lines are not saved across a restart.
- **OP-XY:** A note player: it sits on a track and plays that track's instrument. Each of the 24 keys holds a generated line. Accents go out as loud notes and slides as overlapping notes, so set the instrument to mono or legato to hear a glide. Notes in the track's own pattern chain the keys' patterns. Up to 64 steps, 64 types of line in eight families, density in percent. Press an encoder to undo, change page, bring back the line before or make a new one. Shift + plus opens a step editor. It can't write into the OP-XY's own pattern, and its timing counts from the key press.


## Effects

On the OP-1 Field and the original OP-1, hold **shift** on any of the three for a send for each tape track. The sends work on the
master effect. On the OP-XY each track already has its own send amount.

### clawd delay

A clean delay that stays on the beat, with repeats that bounce left and right. Clawd shouts across a canyon and the walls answer.

| OP-1 Field | Original OP-1 | OP-XY |
| --- | --- | --- |
| <img src="docs/field/syncdelay.gif" alt="clawd delay on the OP-1 Field" width="320"> | <img src="docs/og/syncdelay.gif" alt="clawd delay on the Original OP-1" width="320"> | <img src="docs/xy/syncdelay.gif" alt="clawd delay on the OP-XY" width="320"> |
| [Download](docs/dl/clawd-field-syncdelay.zip) · [Code](op-1-field/synths-and-effects/syncdelay) | [Download](docs/dl/clawd-og-syncdelay.zip) · [Code](op-1/plugins/syncdelay) | [Download](docs/dl/clawd-xy-syncdelay.zip) · [Code](op-xy/syncdelay) |

- **OP-1 Field:** Clean repeats in time with the tempo that bounce left and right. Clawd shouts across a canyon, and each wall lights up and answers when its repeat sounds.
- **Original OP-1:** Clean repeats on the beat clock. Time steps through 11 note lengths from 1/32 to 1/2 with triplets and dotted. Feedback to 95 %, spread, mix. Spread only works on the master, which is the stereo bus. It sets how far apart the canyon's walls stand.
- **OP-XY:** A send effect. Time uses the OP-XY's eight stock note lengths. Feedback to 0.95, spread, and the OP-XY's own dry level. A new time is cross-faded in over 12 ms.

### clawd tape echo

A tape echo on the beat. Repeats darken, and the pitch slides when you turn the time. Clawd feeds the tape back into the machine in loops that grow, shrink and change shape.

| OP-1 Field | Original OP-1 | OP-XY |
| --- | --- | --- |
| <img src="docs/field/tapeecho.gif" alt="clawd tape echo on the OP-1 Field" width="320"> | <img src="docs/og/tapeecho.gif" alt="clawd tape echo on the Original OP-1" width="320"> | <img src="docs/xy/tapeecho.gif" alt="clawd tape echo on the OP-XY" width="320"> |
| [Download](docs/dl/clawd-field-tapeecho.zip) · [Code](op-1-field/synths-and-effects/tapeecho) | [Download](docs/dl/clawd-og-tapeecho.zip) · [Code](op-1/plugins/tapeecho) | [Download](docs/dl/clawd-xy-tapeecho.zip) · [Code](op-xy/tapeecho) |

- **OP-1 Field:** A tape echo in time with the tempo: repeats darken, the pitch slides when time moves, and the speed wobbles a little. Clawd feeds a long loop of tape back into the machine. Its loops grow, shrink and change shape, and every sound rides them round.
- **Original OP-1:** Repeats pass a tone filter and a soft clip, so they darken or thin instead of running away. Turning time slides the pitch like tape, and the speed wanders a little.
- **OP-XY:** A send effect. Feedback to 0.98 through a soft clip, tone darkens or thins each repeat, wow and flutter move the pitch by about 0.3 %. Clawd feeds the tape back into the machine in loops that grow, shrink and change shape, and each sound rides them round.

### clawd spew

A glitch delay that jumps on every step to a metallic ring or a stutter, at 15 rates from 1/1 to 1/128. A big Clawd spews blocks and small Clawds that teleport and open a tunnel, and the picture tears when every knob is near the most.

| OP-1 Field | Original OP-1 | OP-XY |
| --- | --- | --- |
| <img src="docs/field/spew.gif" alt="clawd spew on the OP-1 Field" width="320"> | <img src="docs/og/spew.png" alt="clawd spew on the Original OP-1" width="320"> | <img src="docs/xy/spew.gif" alt="clawd spew on the OP-XY" width="320"> |
| [Download](docs/dl/clawd-field-spew.zip) · [Code](op-1-field/synths-and-effects/spew) | [Download](docs/dl/clawd-og-spew.zip) · [Code](op-1/plugins/spew) | [Download](docs/dl/clawd-xy-spew.zip) · [Code](op-xy/spew) |

- **OP-1 Field:** The glitch delay after the SPEW punch-in of the ACD-TRP app. T3 latches the punch-in. The Field gives an effect no beat position, so steps count from the moment you switch it on. Stutters stay exactly 1/32 or 1/16. The rate has 15 steps, 1/1 to 1/128. Hold shift for a send for each tape track, on the master effect. New screen: a big Clawd spews blocks and small Clawds that teleport and open a tunnel, and the picture tears when every knob is near the most.
- **Original OP-1:** A short feedback delay that jumps on every step to a metallic ring or a 1/32 or 1/16 stutter. Chaos, feedback, rate (15 steps, 1/1 to 1/128), mix. Hold Shift for a send for each tape track, on the master effect. Press the blue knob to release it and again to punch back in. Steps follow the beat clock. New screen: a big Clawd spews blocks and small Clawds that teleport and open a tunnel, and the picture tears when every knob is near the most.
- **OP-XY:** A send effect, and the send is the punch-in: the gate opens while sound reaches it and the tail rings out when it stops. Jumps fall on the sequencer's steps while it plays. The bus level setting is a guess to tune by ear. New screen: a big Clawd spews blocks and small Clawds that teleport and open a tunnel, and the picture tears when every knob but dry is near the most.

The original OP-1 pictures of timestretch and spew are stills. The others are GIFs. All are drawn by
the device code running on a computer.

## What is in this repository

| Folder | What it holds |
| --- | --- |
| [`op-1-field/synths-and-effects`](op-1-field/synths-and-effects) | clawd acid rain, braids, stretch, delay, tape echo, spew, and playloop kit (a drum kit still in progress). Built packs in `packs/` |
| [`op-1-field/bass-drums-and-sequencer`](op-1-field/bass-drums-and-sequencer) | 808 bass, 808 drums, 909 drums, acid seq, each with its built pack |
| [`op-1-field/SUBMITTING.md`](op-1-field/SUBMITTING.md) | How to list the OP-1 Field packs on open-field as betas |
| [`op-1-field/HARDWARE-TESTING.md`](op-1-field/HARDWARE-TESTING.md) | The order to try the packs on a unit, what to watch for, and how to recover |
| [`op-1`](op-1) | The original OP-1 plugins. Built files and sounds in `dist/` |
| [`op-xy`](op-xy) | The OP-XY machines |
| [`archive`](archive) | Blot for all three devices, older OP-1 Field versions and a browser demo |
| [`docs`](docs) | The [web page](https://kingof9x.github.io/TE-Synths-by-claude/), its pictures and the download zips |
| [`tools`](tools) | `make_downloads.py`, which makes the zips again from the folders above, and `paisley.py`, which draws clawd braids' paisley wheels for all three devices |

Each folder's README says how to build and test it.

## Licences and credits

Each part keeps its own licence. There is no single licence for the whole repository.

| Part | Licence |
| --- | --- |
| Original OP-1 plugins | GPL-3.0-or-later with the OP-1 firmware permission ([LICENSE](op-1/LICENSE), [NOTICE](op-1/NOTICE)) |
| OP-XY machines | Clawd Acid Rain and Clawd Braids MIT, the others GPL-3.0-or-later ([op-xy](op-xy#licences)) |
| OP-1 Field clawd acid rain, clawd braids, playloop kit | MIT |
| OP-1 Field timestretch | AGPL-3.0-only ([LICENSE](op-1-field/synths-and-effects/timestretch/vendor/LICENSE)) |
| OP-1 Field 808 bass, drum kits, acid seq | See the `NOTICE` in each folder |
| OP-1 Field effects, build scripts and shared files | No licence chosen yet |

Built on the work of others:

- [open-field](https://github.com/LaP0573/open-field) by LaP0573, [op1r](https://github.com/pcppcp/op1r) by pcppcp and [Open-XY](https://github.com/etcetc000/open-xy) by etcetc000 make custom code on these devices possible.
- [Acid Rain](https://github.com/frankoooooooo/acid-rain) by frankoooooooo, and [Open303](https://github.com/RobinSchmidt/Open303) by Robin Schmidt.
- [Mutable Instruments Braids](https://github.com/pichenettes/eurorack) by Emilie Gillet, by way of the [Open-XY core machines](https://github.com/etcetc000/open-xy-core-machines).
- Clawd is Anthropic's mascot. Its motion follows timings measured by [Ayotomiwa Wale-Durojaye](https://tympanus.net/codrops/2026/05/05/reverse-engineering-claude-ais-mascot-animations-with-svg-and-gsap/).

Not affiliated with Teenage Engineering, Mutable Instruments or Anthropic. No Teenage Engineering firmware is included.
