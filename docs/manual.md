# Pulsar user manual

Pulsar 1.1 · an [Open-XY](https://github.com/etcetc000/open-xy) note player for the OP-XY

Pulsar turns a drum track into a rhythm machine. Choose a rhythm with an encoder, press START and Pulsar plays
the track's drum kit by itself: grooves with variations, fills, breaks, build-ups and an auto-arrangement that
moves through intro, main, peak and break sections. The keyboard doesn't play pads any more. It performs the
rhythm: start, stop, fill, break, roll, stutter, and mutes for twelve groups of instruments.

![Pulsar's page on the OP-XY screen](images/screen.png)

**Contents:** [What you need](#what-you-need) · [Quick start](#quick-start) · [The screen](#the-screen) ·
[Keys](#keys) · [Encoders](#encoders) · [Rhythms, variations and arrangement](#rhythms-variations-and-arrangement) ·
[Playing live](#playing-live) · [Recording and the sequencer](#recording-and-the-sequencer) ·
[Turning a groove into notes](#turning-a-groove-into-notes) · [The kit](#the-kit) · [Saving](#saving) ·
[Troubleshooting](#troubleshooting) · [Not yet confirmed on a device](#not-yet-confirmed-on-a-device)

## What you need

- An OP-XY in **developer mode**, running an Open-XY firmware that includes Pulsar. See the
  [README](../README.md#get-pulsar) for how to get one. You can always go back to the stock OS.
- A **drum track with a sample kit** that uses the stock drum layout: the stock kits do, and so does any kit
  built on the same note map (see [The kit](#the-kit)).
- Optional: the **Pulsar snapshot** firmware extension, which writes a groove into the pattern as plain notes.
  It needs Pulsar in the same firmware and is not in the Open-XY catalog yet, so for now it comes only with a
  firmware you build yourself (see the [README](../README.md#get-pulsar)).

Pulsar is a *player*, like the stock arpeggiator: it sits between the keyboard and the track's sound. It needs no
setup beyond choosing it.

## Quick start

1. Select a drum track with a sample kit and choose **Pulsar** as its player.
2. Turn **HOLD** (page 2, fourth encoder) to **on**, so the rhythm keeps playing after you let go.
3. Turn **RHYTHM** (page 1, first encoder): the needle runs along the dial. Pick, say, `HOUSE`.
4. Press **F**, the lowest key of the track's octave: this is **START**. The groove plays at the project tempo
   and the START key flashes on every beat.
5. Tap **A** for a fill, hold **F#** for a break, tap a key in the upper octave to mute a group of instruments.
6. Tap **E** (END): a fill, a final kick and crash on the next downbeat, then Pulsar stops. **G** stops at once.

With HOLD **off**, Pulsar plays only while START is held, the way the stock arpeggiator plays while you hold a
key. That suits the sequencer: a long START note is a long groove.

## The screen

Pulsar draws its own page, styled like an old radio's tuning dial.

- **Header** (top): the eight controls on two pages, RHYTHM VAR FILL ACCENT and GEN RATE DENS HOLD. Pressing any
  encoder switches pages; the bar slides to the page you are on. The header shows short codes: `RK1` is ROCK 1,
  `hous` is HOUSE (see [the rhythm list](rhythms.md)).
- **The dial**: one tick for every rhythm. The upper band holds the 45 retro rhythms, the lower band the 33 modern
  genres, with the families named on the glass (beat, waltz, odd, swing, ballroom, latin, ska / house, techno,
  breaks, club). Longer ticks mark where a family begins. The **needle** stands on the rhythm under the RHYTHM
  encoder. Retro codes in the header are in capitals (`RK1`), modern ones in small letters (`hous`), so you
  can tell the band while turning.
- **The status line**, across the middle of the glass, in two columns:

  | Situation | Left column | Right column |
  | --- | --- | --- |
  | Stopped | the band, the place in it, the name: `RETRO 01/45 ROCK 1` | the rhythm's tempo and metre: `120 4/4` |
  | Playing | the name and the variation: `WALTZ C`, `HOUSE GROOVE A` | bar and beat, metre: `004.2 3/4` |
  | A fill, build-up or ending | the name and what is happening: `HOUSE CLAP FILL`, `HOUSE BUILD`, `HOUSE END` | bar and beat |
  | A new rhythm waiting for the next bar | `HOUSE >DEEPHSE` | bar and beat |
  | Shift held | `2ND` and the groups playing their second voice: `2ND BD HH` | more groups, if they don't fit |

  The tempo shown while stopped is the rhythm's own suggestion; Pulsar always plays at the project tempo.
- **The keys** (bottom): the OP-XY's two rows of round keys, each with a pictogram of its function. A PLAY key
  lights while its function runs; START flashes on every beat (twice on the bar's first). A MUTE key is bright
  while its group plays and turns dark when the group is muted. With Shift held, a ring of light marks the groups
  on their second voice. The short line between CRASH and END matches the line printed on the OP-XY's case
  between D and E.
- **The magic eye** on the right closes on the beat, together with the START lamp, like a tuning indicator.

## Keys

![Pulsar's key map](images/keys.svg)

The lowest octave of the track (F to E) is **PLAY**: the lower row acts on a tap, the upper row while held. The
next octave is **MUTE**. Keys are read relative to the track's lowest key, so octave shifting moves them with
the keyboard.

### PLAY (lower octave)

| Key | Function | What it does |
| --- | --- | --- |
| F | **START** | Starts the rhythm on step 1. Pressed while playing it re-syncs: on the downbeat nothing changes, in the first half of a bar the bar restarts, in the second half the next bar starts early |
| F# (hold) | **BREAK** | No kick, snare or clap while held; a crash on the next beat when you let go |
| G | **STOP** | Stops at once |
| G# (hold) | **DROP** | Only the kick plays while held |
| A | **FILL** | A fill from the next half bar (pressed in the second half of a bar: the whole next bar) |
| A# (hold) | **ROLL** | Hats and shaker in 32nds, snare hits as rolls |
| B | **BUILD** | A build-up, then a crash; in the auto-arrangement the peak section follows |
| C | **CORE** | Toggle: only kick, snare and closed hat play |
| C# (hold) | **STUT** | Loops the current beat while held; the bar clock keeps running underneath, so the groove comes back in time |
| D | **CRASH** | One crash, now |
| D# (hold) | **VARY** | The groove mutates as if GEN were at 100 % while held |
| E | **END** | A fill, then kick and crash on the next downbeat, and stop. Also stops a latched rhythm (HOLD on) |

### MUTE (upper octave)

The twelve upper keys, F to E, are the groups **KICK, SNARE, CLAP, RIM, HAT, OHAT, CYM, TOM, CONGA, BELL, SHAKE,
PERC**.

- **Tap**: mutes the group at once; tap again to bring it back.
- **Hold longer than an eighth note**: mutes the group only while held, for quick drop-outs.
- **Hold + turn DENS**: changes that group's density (see [Encoders](#encoders)).
- **Shift + tap**: the group switches to its **second voice** and stays there until you switch it back:

  | Group | Second voice |
  | --- | --- |
  | KICK | pad 53 → 54 |
  | SNARE | 55 → 56 |
  | CLAP | 58 → 60 |
  | RIM | 57 → 64 |
  | HAT | 61 → 62 |
  | OHAT | 63 → 66 |
  | CYM | crash and ride swap |
  | TOM | plays the congas (71, 72) |
  | CONGA | plays the toms (65, 67) |
  | BELL | cowbell and clave swap |
  | SHAKE | plays pad 76 |
  | PERC | 74 and 75 swap |

## Encoders

Press any encoder to switch between the two pages.

| Page 1 | Values | What it does |
| --- | --- | --- |
| **RHYTHM** | 45 retro rhythms, then 33 modern genres | The rhythm. While playing, a new choice starts with the next bar |
| **VAR** | 1-12, auto | The variation; *auto* is the auto-arrangement. See [below](#rhythms-variations-and-arrangement) |
| **FILL** | off, 2, 4, 8, 16 | An automatic fill every that many bars |
| **ACCENT** | 0, 25, 50, 75, 100 | Depth of accents, ghost notes and the dynamics of each position in the beat. 0 = every hit equal |

| Page 2 | Values | What it does |
| --- | --- | --- |
| **GEN** | off, hum, 15, 30, 60, 100 | Generative amount: random ghost notes, rolls and drop-outs, plus timing and velocity humanize. *hum* = humanize only. Random, but repeatable (see [Recording](#recording-and-the-sequencer)) |
| **RATE** | half, x1, x2 | The rhythm at half or double the project tempo. Bar lines stay on the project's grid |
| **DENS** | -3 to +3 | Density, by detents: thins out or fills in the pattern. Alone it changes every group; with a MUTE key held, only that group (the header shows e.g. `HH-2`). Not saved with the project |
| **HOLD** | off, on | off: plays while START is held. on: keeps playing until STOP, END or HOLD off |

## Rhythms, variations and arrangement

The [rhythm list](rhythms.md) has all 78 rhythms with their codes, metres, suggested tempi and how many
variations and fills each has.

**Retro rhythms** (rock, disco, funk, waltzes, mazurka and polonaise, 5/4 and 7/8 and 9/8, swing, ballroom, latin,
ska and reggae) have up to six variations, **A** to **F**. VAR goes through them, then through **sequences** that
play one variation per bar, as far as the rhythm has the letters: `AB`, `CD`, `EF`, `AAAB`, `ABCD`, `CCCD`.
*auto* plays the phrase A A A B (C C C D after it, when the rhythm has four or more variations).

**Modern genres** (house, techno, trance, electro, breaks, drum & bass, dubstep, footwork, baile funk, reggaeton,
trap, boom bap and more) have up to twelve variations, each with a role: **m**ain, **i**ntro, **p**eak, **b**reak
or build-**u**p. The header shows the number and the role (`3m`, `8p`); the status line shows the variation's name
(`GROOVE A`, `DEEP`, `PEAK`). *auto* is the **auto-arrangement**: Pulsar moves through intro, main, peak and break
sections by itself, with fills between them. BUILD takes it to the peak.

**Fills** come from each rhythm's own set: automatically every 2-16 bars (FILL), on the FILL key, before END
and at section changes in the auto-arrangement.

## Playing live

- **Start on the one.** START always begins on step 1. To line Pulsar up with something else that is playing,
  press START again on the downbeat: in the first half of a bar it restarts the bar, in the second half it starts
  the next one.
- **Change rhythm in time.** Turn RHYTHM while playing: the new rhythm takes over at the next bar line, and the
  status line shows `>NAME` until it does.
- **Breakdowns.** Hold BREAK (F#) and let go for a crash on the beat, hold DROP (G#) for kick only, hold STUT
  (C#) for a stutter, hold ROLL (A#) into a drop.
- **Build-ups.** Tap BUILD (B); in the auto-arrangement the peak section follows the crash.
- **Strip it down.** CORE (C) leaves only kick, snare and closed hat; tap again for everything.
- **Endings.** END (E) plays a fill, a final kick and crash on the next downbeat and stops.

## Recording and the sequencer

The OP-XY sequencer records Pulsar's **keys**, not the hits Pulsar generates. The piano roll is a score of
performance gestures: a long F is a stretch of groove, a short A is a fill there, a held F# a break.

- Pulsar's randomness is seeded by rhythm, variation and bar number, so a recording plays back the same, bar for
  bar, every time.
- A **START note on step 1** of a pattern restarts the bar on every loop. A player can't read the song position,
  so this is the only way to keep Pulsar in sync with the sequencer. With HOLD off, the START note's length is
  the playing time.
- **Not recorded:** DENS (it is player state) and Shift. A recorded Shift + MUTE plays back as a plain mute
  toggle, so set second voices before recording.

## Turning a groove into notes

With the **Pulsar snapshot** extension in the firmware, **double-tap Record** writes Pulsar's part into the
selected track's pattern as plain pad notes with velocity, computed from bar 1 with the current settings. Then
take Pulsar off the track: the pattern plays the groove on its own and you can edit every hit. Stock Undo brings
the old notes back. Details and limits are in the [extension's README](../extensions/pulsarsnap/README.md).

## The kit

Pulsar plays absolute pads, notes 53 to 76 (the stock drum layout). Each group needs its sounds under these notes:

| Group | Pads (note) |
| --- | --- |
| KICK | 53 (second voice 54) |
| SNARE | 55 (56) |
| CLAP | 58 clap / snap (60) |
| RIM | 57 (64) |
| HAT | 61 closed (62) |
| OHAT | 63 open (66) |
| CYM | 66 ride, 68 crash |
| TOM | 65, 67, 69 |
| CONGA | 71, 72, 65 |
| BELL | 73 cowbell, 64 clave, 75 metal |
| SHAKE | 59 tambourine, 60 shaker (76) |
| PERC | 74 guiro, 75 |

A kit with an empty pad simply leaves that hit silent. Pulsar sends a silent placeholder on pad 127 when a bar
starts with a rest, so keep pad 127 empty.

## Saving

Projects save Pulsar's eight controls with the track (RHYTHM, VAR, FILL, ACCENT, GEN, RATE, HOLD and DENS's
position). Mutes, second voices, CORE and per-group density are performance state: they start from zero when a
project loads.

## Troubleshooting

| Symptom | Cause and fix |
| --- | --- |
| The keys play drum sounds instead of controlling Pulsar | Pulsar isn't the track's player, or the track isn't a drum track. Choose Pulsar as the player |
| START plays one bar and stops when I let go | HOLD is off: Pulsar plays while START is held. Turn HOLD on |
| Some instruments are missing | The group is muted (its MUTE key is dark), CORE is on (the C key is lit), DENS is low, or the kit has no sample under that pad |
| The wrong sound plays for a group | The group may be on its second voice: hold Shift and look for a ring around its key; Shift + tap switches it back |
| A new rhythm doesn't start straight away | Rhythm changes wait for the next bar line, so the groove never jumps |
| A recorded part sounds different | DENS and second voices are not recorded; set them the same before playback |
| Pulsar drifts from the song | A player can't read the song position: put a START note on step 1 of the pattern |

## Not yet confirmed on a device

Pulsar is tested on a PC (the SDK's host tests and browser preview) and on the developer's OP-XY. These points
still need a broader device check ([QA.md](../QA.md)):

- Whether the project's **swing** reaches the player's output. If it doesn't, `kGenreSwing = 1` in
  `machines/pulsar/player.cpp` enables each genre's built-in swing instead.
- The drum sampler's **velocity curve**: audible ghost notes, accents that don't clip.
- **Gated pads**: each update releases the previous notes, so a gated pad is cut at its next hit.
- Pulsar 1.1 draws its own page (SDK 1.26). The SDK's docs list that path as not yet run on a device; report
  anything odd on the screen.

Report problems at the repository's issues, with the firmware and OS version and what you did.
