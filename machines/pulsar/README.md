# Pulsar

Technical reference for the player. For playing it, read the [user manual](../../docs/manual.md).

A note player for a **drum track with a sample kit**. Pulsar counts the stock player clock (240 steps per quarter
note at the project tempo) and plays the kit's pads itself on every sixteenth (or triplet step). The keys do not
play pads: they perform the machine (start, stop, fill, break, build, roll, stutter, drop, core, vary) and mute
groups of instruments.

## Kit layout

Pads are addressed absolutely, as notes 53..76 (the stock drum layout); keys are read relative to the track's
lowest key. The kit needs these sounds under these notes:

| Group | Pads (note) |
| --- | --- |
| KICK | 53 |
| SNARE | 55 |
| CLAP | 58 (clap, snap) |
| RIM | 57 |
| HAT | 61 (closed) |
| OHAT | 63 (open) |
| CYM | 66 (ride), 68 (crash) |
| TOM | 65, 67, 69 |
| CONGA | 71, 72, 65 |
| BELL | 73 (cowbell), 64 (clave), 75 (metal) |
| SHAKE | 59 (tambourine), 60 (shaker) |
| PERC | 74 (guiro), 75 |

## Keys

Lower octave = PLAY: the lower row acts on a tap, the upper row while held. Upper octave = MUTE.

| Key | Function | What it does |
| --- | --- | --- |
| F | **START** | starts the rhythm at step 1. Pressed while playing it re-syncs: on the downbeat nothing changes, in the first half of a bar the bar restarts, in the second half the next bar starts |
| F# (hold) | **BREAK** | no kick, snare or clap while held; a crash on the next beat when released |
| G | **STOP** | stops at once |
| G# (hold) | **DROP** | only the kick plays while held |
| A | **FILL** | a fill from the next half bar (in the second half: the whole next bar) |
| A# (hold) | **ROLL** | hats and shaker in 32nds, snare hits as rolls |
| B | **BUILD** | a build-up, then a crash; in the auto-arrangement the peak section follows |
| C | **CORE** | toggle: only kick, snare and closed hat |
| C# (hold) | **STUT** | the current beat loops; the bar clock keeps running underneath |
| D | **CRASH** | one crash now |
| D# (hold) | **VARY** | the groove mutates at GENERATE 100 % while held |
| E | **END** | a fill, then kick + crash on the next downbeat and stop. Also ends a latched rhythm (HOLD on) |
| upper F..E | **MUTE** | 12 groups: KICK, SNARE, CLAP, RIM, HAT, OHAT, CYM, TOM, CONGA, BELL, SHAKE, PERC. A press toggles at once; held longer than an eighth it mutes only while held. Held + DENS = that group's density |
| Shift + upper F..E | **2nd voice** | the group plays its second sound (table below), kept until toggled back |

Second voices: KICK 53→54, SNARE 55→56, CLAP 58→60, RIM 57→64, HAT 61→62, OHAT 63→66; CYM swaps crash and ride;
TOM plays the congas 71/72; CONGA plays toms 65/67; BELL swaps cowbell and clave; SHAKE plays 76; PERC swaps 74/75.

Notes in the OP-XY sequencer work the same way: a START note on step 1 restarts the bar every loop (the only sync
with the song position, which a player cannot read). With HOLD off the START note's length is the playing time.

## Encoders

Any encoder press switches between the two pages.

| Page 1 | Values |
| --- | --- |
| **RHYTHM** | 45 retro rhythms, then 33 modern genres. While playing, a new choice starts with the next bar |
| **VAR** | 1..12, auto. Retro: A, B and alternations; modern: the variation (intro, main, peak, break, build...); auto = auto-arrangement |
| **FILL** | automatic fill every off, 2, 4, 8 or 16 bars |
| **ACCENT** | 0..100: depth of accents, ghosts and position-in-the-beat dynamics |

| Page 2 | Values |
| --- | --- |
| **GEN** | off, hum, 15, 30, 60, 100: random ghosts, rolls and drop-outs, with timing and velocity humanize (hum = humanize only) |
| **RATE** | half, x1, x2: the rhythm at half or double the project tempo. Bar lines stay on the project's grid |
| **DENS** | density -3..+3 by detents: all groups, or the held MUTE key's group. Not saved with the project |
| **HOLD** | off: plays while START is held (like stock arpeggio); on: latches until STOP, END or HOLD off |

## Recording

The sequencer records Pulsar's **keys**, not the generated hits, so the piano roll is a score of performance
gestures: a long F = groove, a short A = fill here, a held F# = break. The random generator is seeded by rhythm,
variation and bar number, so playback repeats the recording exactly. To turn the generated part into plain pad
notes, use the [pulsarsnap](../../extensions/pulsarsnap/README.md) extension.

Not recorded: DENS (player state) and Shift (a recorded Shift + MUTE plays back as a mute toggle; set second
voices before recording).

## Screen

Pulsar draws its own page (SDK 1.26, "A player's own drawn page"): the SDK's two-page header, a tuning-dial
readout (a scale of every rhythm, the families named, a needle on the chosen one), a status line in two columns
(a text slot holds 23 characters) and the OP-XY's two rows of round keys with a pictogram each. A PLAY key's lamp
lights while its function runs; START blinks on the beat. A MUTE key's shade shows whether its group plays; with
Shift held a ring marks the groups on their second voice. The [user manual](../../docs/manual.md#the-screen)
describes every state of the line.

## Files

| File | Role |
| --- | --- |
| `machine.json`, `definition.json` | the player and its eight controls (`"press": "page"`) |
| `player.cpp` | the engine: clock, bar plan, arrangement, fills, mutations, density, dynamics, keys, what the page shows (`compose`); publishes its settings and `render()` for pulsarsnap |
| `snapshot.hpp` | the interface shared with pulsarsnap |
| `patterns.hpp` | rhythm data |
| `display.h`, `display.cpp` | the drawn page: header, dots (lamps, needles, rings) and the status line's two columns |
| `artwork.py`, `panel.svg.fragment`, `art.hpp` | the page artwork and its node positions (`python artwork.py` regenerates both) |
| `scale.json` | where each rhythm family starts on the dial (written by the pattern generator) |
| `tests/engine.cpp` | host tests: record model, determinism, RATE alignment, render vs. live |

## Not yet confirmed on a device

The SDK and these tests run on a PC; see [QA.md](../../QA.md) for the device pass.

- Whether the project's swing reaches the player's output (`kGenreSwing = 1` in `player.cpp` enables each
  genre's built-in swing instead).
- The drum sampler's velocity curve (audible ghosts, accents not clipping).
- Gated pads: each update releases the previous tones of the record, so a gated pad is cut at the next hit.
- The silent placeholder tone (pad 127) when a bar starts with a rest assumes the kit has no sample on 127.
