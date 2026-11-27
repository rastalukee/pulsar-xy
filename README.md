# Pulsar for the OP-XY

**A rhythm composer that lives on a drum track.** Pulsar is an [Open-XY](https://github.com/etcetc000/open-xy)
note player: pick a rhythm with an encoder, press START, and it plays the track's drum kit by itself, with
variations, fills, breaks, build-ups and an auto-arrangement. The keyboard performs it.

![Pulsar's page on the OP-XY screen](docs/images/screen.png)

- **78 rhythms.** 45 retro rhythms in the spirit of the classic preset rhythm boxes (rock, disco, funk, waltz,
  mazurka, polonaise, 5/4, 7/8 and 9/8, swing, ballroom, bossa nova, samba, ska, reggae and more) and 33 modern
  genres (house, techno, trance, electro, breaks, drum & bass, dubstep, footwork, baile funk, reggaeton, trap,
  boom bap and more). [The full list](docs/rhythms.md).
- **A performance keyboard.** START, STOP, FILL, BREAK, DROP, ROLL, BUILD, CORE, STUTTER, CRASH, VARY and END
  on the lower octave, twelve mute groups with a second voice each on the upper one.
- **An arrangement that moves.** Variations and variation sequences, automatic fills every 2-16 bars, intro, main,
  peak and break sections in the auto-arrangement, accents and ghost notes, a generative amount for grooves
  that evolve, half and double time, per-group density.
- **Recordable and repeatable.** The sequencer records the keys you press; Pulsar's randomness is seeded, so
  playback repeats the performance bar for bar.
- **Notes when you want them.** The optional **Pulsar snapshot** extension writes the groove into a pattern as
  plain pad notes with a double-tap on Record (for now in a firmware you build yourself; see
  [Get Pulsar](#get-pulsar)).

**[Read the user manual](docs/manual.md)**: quick start, the screen, every key and encoder, recording,
troubleshooting.

## What's in this repository

| Folder | What | Catalog ID |
| --- | --- | --- |
| [`machines/pulsar`](machines/pulsar/README.md) | the note player | `pulsar` (player) |
| [`extensions/pulsarsnap`](extensions/pulsarsnap/README.md) | firmware extension: double-tap Record writes Pulsar's part into the track's pattern as pad notes | `pulsarsnap` (extension) |
| [`docs`](docs/manual.md) | user manual, rhythm list, images | |

## Get Pulsar

Pulsar runs inside an Open-XY firmware on an OP-XY in **developer mode**. Open-XY builds that firmware from the
OS on your own device; read the builder's guide before installing, and keep in mind that you can always return
to the stock OS.

1. **From the Open-XY builder** (recommended, once Pulsar is published in the catalog): open
   [open-xy.com](https://open-xy.com/), choose **Pulsar** among the community machines and follow the builder's
   steps. Pulsar 1.1 needs SDK 1.26 or later, so it reaches open-xy.com with the first SDK release that carries
   1.26; [beta.open-xy.com](https://beta.open-xy.com/) follows the SDK's `staging` branch and gets it first.
   **Pulsar snapshot** is not in the catalog yet: it calls into Pulsar's code, and the builder cannot yet tie an
   extension to the machine it needs, so for now it comes only with a firmware you build yourself (below).
2. **Build it yourself** with the [Open-XY SDK](https://github.com/etcetc000/open-xy): a personal kit with
   `--machine machines/pulsar --extension extensions/pulsarsnap` (see the SDK's
   [builder guide](https://github.com/etcetc000/open-xy/blob/staging/docs/builder.md)). The builder's
   *Import machines ZIP* can't add players or extensions yet, so a machine pack is not an option for Pulsar.

On the OP-XY, give a drum track a sample kit with the stock drum layout and choose Pulsar as its player. Then
follow the [quick start](docs/manual.md#quick-start).

## Quick reference

![Pulsar's key map](docs/images/keys.svg)

| Encoder page 1 | | Encoder page 2 | |
| --- | --- | --- | --- |
| **RHYTHM** | 45 retro + 33 modern | **GEN** | off, hum, 15-100 % |
| **VAR** | 1-12, auto (arrangement) | **RATE** | half, x1, x2 |
| **FILL** | off, every 2/4/8/16 bars | **DENS** | -3..+3 (hold a MUTE key: that group) |
| **ACCENT** | 0-100 | **HOLD** | off (play while held), on (latch) |

Press any encoder to switch pages. Shift + a MUTE key switches that group to its second voice.

## Build from source

With the SDK checked out beside this repository as `../open-xy` (branch `staging`, SDK 1.26 or later):

```sh
python ../open-xy/sdk.py test --machine machines/pulsar --extension extensions/pulsarsnap
python ../open-xy/sdk.py test --machine machines/pulsar --extension extensions/pulsarsnap --firmware
```

The first runs the host tests and builds the browser preview (`python ../open-xy/tools/serve_harness.py
--preview <folder>` serves it); the second also compiles the firmware module with the pinned Blackfin tools.
`machines/pulsar/artwork.py` regenerates `panel.svg.fragment` and `art.hpp`; `patterns.hpp` holds the rhythm data.
On-device checks before a release: [QA.md](QA.md). Notes for contributors and coding agents:
[AGENTS.md](AGENTS.md).

## Changes

- **1.1.1**: the status line no longer names muted groups (the MUTE keys' shades show them, and the names
  crowded the line); a rhythm waiting from the other pool shows both labels without the pool's name. The line
  between the PLAY and MUTE halves gives way to a short line between CRASH (D) and END (E), where the OP-XY's case
  has one. A user manual and a rhythm list.
- **1.1.0**: Pulsar draws its own page (SDK 1.26) instead of the SDK's dot page, so it no longer depends on
  etcetc000/open-xy#543. The page looks the same, except that the status line is two columns (a text slot holds
  23 characters). The sound, controls and saved projects are unchanged.
- **1.0.0**: first release.

## Licence

MIT, see [LICENSE](LICENSE). The rhythms are this project's own data. Pulsar is not affiliated with or endorsed
by teenage engineering; OP-XY is a trademark of teenage engineering.
