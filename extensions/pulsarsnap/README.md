# Pulsar snapshot (`pulsarsnap`)

An Open-XY firmware extension for the [Pulsar](../../machines/pulsar/README.md) player. **Double-tap Record** and
Pulsar's part, computed from bar 1 with its current settings, is written into the selected track's pattern as plain
pad notes (53..76) with velocity. The pattern then plays it like any other, without the player. The write replaces
the pattern's notes in one undo step: stock Undo brings the old notes back.

Claims the `record_double_tap` gesture; uses the `edit_notes` and `notify` actions. The Open-XY core extension
`capture` claims the same gesture, so a firmware holds one of the two.

## Use

1. On a drum track with a sample kit and Pulsar, set the groove as it should sound: RHYTHM, VAR, FILL, ACCENT,
   GEN, RATE, DENS, mutes, second voices, CORE.
2. With that track selected, tap **Record twice** (two short taps within 350 ms; a hold, a chord with another
   key or Shift cancels the gesture and Record works as usual).
3. A popup such as `pulsar: 2 bars` confirms the write.
4. **Take Pulsar off the track** (or move the pattern to a track without a player). Notes 53..76 are Pulsar's
   keys, so with Pulsar still on the track the pattern would trigger its functions instead of playing the part.

The part is what the track would hear from a live START on a bar line: the same hits and velocities, random fills,
auto-arrangement, automatic fills, GEN, density, mutes, second voices and CORE. Performance gestures (BREAK, ROLL,
BUILD, END, STUT, DROP, VARY, a FILL key) are not part of it; record those as Pulsar keys.

## Limits

- **Whole bars, up to 120 notes** (stock's note container). A dense groove is 30-50 notes a bar, so a 4-bar
  pattern may get 2-3 bars (`pulsar: 3 of 4 bars`) and the rest stays empty. Lower DENS, mute groups or use a
  shorter pattern to fit more.
- **Grid.** One Pulsar bar in 4/4 is 16 pattern steps at RATE x1 (32 at half, 8 at x2); 3/4 rhythms take 12. The
  track's step length is taken into account.
- **Note length:** one Pulsar step, or up to the next hit of the same pad when that is closer (rolls).
- **Which Pulsar:** the player API does not tell which track an instance is on, so the extension takes the
  instance that last played, got a key or saw an encoder move. With two Pulsars, play or tap the right one first.

## Popups

| Popup | Meaning |
| --- | --- |
| `pulsar: N bars` / `pulsar: N of M bars` | N bars written (of the M the pattern holds) |
| `pulsar: play it first` | no Pulsar has published its settings since boot: press START or any Pulsar key |
| `pulsar: no pattern here` | the selected track has no editable pattern |
| `pulsar: pattern too short` | one Pulsar bar does not fit the pattern: lengthen it or use RATE x1/x2 |
| `pulsar: bar too busy` | the first bar has more than 120 hits |
| `pulsar: silent part` | everything is muted |
| `pulsar: not written` | stock refused, or wrote only part (undo it with stock Undo) |

## Build

The extension needs Pulsar in the same firmware: it links against the player's published settings and `render()`
(`machines/pulsar/snapshot.hpp`). Host test: `tests/snapshot.cpp` checks that the written part matches live play.
