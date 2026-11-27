# Pulsar for the OP-XY

A rhythm composer that lives on a drum track. Pulsar is an [Open-XY](https://github.com/etcetc000/open-xy)
note player: pick a rhythm with an encoder, press START and it plays the track's drum kit by itself,
with variations, fills, breaks, build-ups and an auto-arrangement. The keyboard performs it.

| Folder | What | Catalog ID |
| --- | --- | --- |
| [`machines/pulsar`](machines/pulsar/README.md) | the note player | `pulsar` (player) |
| [`extensions/pulsarsnap`](extensions/pulsarsnap/README.md) | firmware extension: double-tap Record writes Pulsar's part into the track's pattern as pad notes | `pulsarsnap` (extension) |

- 45 retro rhythms (rock, swing, waltz, bossa nova, latin and more, in 4/4, 3/4, 5/4, 6/8, 7/8 and 9/8) and
  33 modern genres (house, techno, garage, drum & bass, dubstep, amapiano, footwork, baile funk and more).
- Variations, automatic fills every 2-16 bars, accents and ghosts, a GENERATE amount for evolving grooves,
  half / double time, per-group density and 12 mute groups with a second voice each.
- Deterministic: a recorded performance plays back the same, bar for bar.

## Install

Pulsar is built into a firmware image by the Open-XY builder: open [open-xy.com](https://open-xy.com/), choose
**Pulsar** (and, if you want it, the **Pulsar snapshot** extension) among the community machines, then follow the
builder's steps. On the OP-XY, give a drum track a sample kit and choose Pulsar as its player.

The firmware runs only on an OP-XY in developer mode with the OS version the builder asks for. Read the
builder's guide first; you can always return to the stock OS.

**SDK requirement.** Pulsar 1.1 draws its own page ("A player's own drawn page", SDK 1.26) and needs no SDK
change; it builds on the SDK's `staging`. The builder at open-xy.com offers it once `main` carries SDK 1.26
(beta.open-xy.com follows `staging`). Pulsar 1.0 used optional player dots proposed in etcetc000/open-xy#543;
1.1 replaces them.

## Build from source

With the SDK checked out beside this repository as `../open-xy`:

```sh
python ../open-xy/sdk.py test --machine machines/pulsar --extension extensions/pulsarsnap
python ../open-xy/sdk.py test --machine machines/pulsar --extension extensions/pulsarsnap --firmware
```

`machines/pulsar/artwork.py` regenerates `panel.svg.fragment` and `art.hpp` (where `display.cpp` finds the
artwork's nodes). `patterns.hpp` holds the rhythm data.

On-device checks before a release: [QA.md](QA.md).

## Changes

- **1.1.0**: Pulsar draws its own page (SDK 1.26) instead of the SDK's dot page, so it no longer depends on
  etcetc000/open-xy#543. The page looks the same, except that the status line is two columns (a text slot holds
  23 characters): name and place on the left from the scale's first tick, tempo or position, metre and mutes on
  the right, ending at its last tick. The sound, controls and saved projects are unchanged.
- **1.0.0**: first release.

## Licence

MIT, see [LICENSE](LICENSE). The rhythms are this project's own data. Pulsar is not affiliated with or endorsed
by teenage engineering; OP-XY is a trademark of teenage engineering.
