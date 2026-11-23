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

**SDK requirement.** Pulsar's dial needle and its STOP/CRASH lamps use optional player dots 24..31 and
`Display::dx`, proposed to the SDK in [etcetc000/open-xy#543](https://github.com/etcetc000/open-xy/pull/543).
Until that is merged, Pulsar builds only with an SDK that carries it.

## Build from source

With the SDK checked out beside this repository as `../open-xy`:

```sh
python ../open-xy/sdk.py test --machine machines/pulsar --extension extensions/pulsarsnap
python ../open-xy/sdk.py test --machine machines/pulsar --extension extensions/pulsarsnap --firmware
```

`machines/pulsar/artwork.py` regenerates `panel.svg.fragment`. `patterns.hpp` holds the rhythm data.

On-device checks before a release: [QA.md](QA.md).

## Licence

MIT, see [LICENSE](LICENSE). The rhythms are this project's own data. Pulsar is not affiliated with or endorsed
by teenage engineering; OP-XY is a trademark of teenage engineering.
