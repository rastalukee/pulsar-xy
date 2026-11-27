# Testing Pulsar on an OP-XY

Run from top to bottom in one project before tagging a release, on a firmware built from the commit being
tagged. Note the SDK commit, the OS version and the firmware each full pass used. Host tests
(`python ../open-xy/sdk.py test --machine machines/pulsar --extension extensions/pulsarsnap`) don't replace these:
they can't hear the sound or see the screen. Report a failure with the section, the line and what you saw.

## Setup

- Build a firmware with Pulsar and the Pulsar snapshot extension and install it.
- Create a project **plain** without Pulsar (track 1: a stock sound) and save it.
- Create a project **qa**. Track 1: a drum sample kit with the stock drum layout; choose Pulsar as its player.

## Page and controls

- [ ] The page draws: dial, status line, two rows of round keys with pictograms, lamps. (1.1 draws its own page,
      SDK 1.26; the SDK's own docs say that path had not yet run on a device: report anything odd.)
- [ ] The status line's two columns: the left starts under the dial's first tick, the right ends under its last;
      they never overlap, also with a long name (MODERN, a fill's name) and a rhythm of the other pool waiting
      (`HOUSE >REGGAE`). The line names no muted groups: the MUTE keys' shades show them.
- [ ] A short line stands between the CRASH (D) and END (E) keys, where the OP-XY's case has one; no long line
      between the PLAY and MUTE halves.
- [ ] Switch to another track and back, and to another player and back: the page redraws whole (header, needle,
      lamps, line).
- [ ] Any encoder press switches pages; the header shows RHYTHM VAR FILL ACCENT / GEN RATE DENS HOLD, the bar
      slides to the page shown.
- [ ] Each encoder steps one choice per detent on both pages; values fit the header.
- [ ] RHYTHM moves the needle along the dial; while playing a new rhythm starts with the next bar.

## Playing

- [ ] START (F) plays from step 1, the START lamp blinks on the beat; STOP (G) stops at once.
- [ ] START again while playing re-syncs (downbeat: no change; first half: bar restarts; second half: next bar).
- [ ] FILL (A), BUILD (B), CORE (C, toggle), CRASH (D), END (E) on a tap; their lamps light while they run.
- [ ] BREAK (F#), DROP (G#), ROLL (A#), STUT (C#), VARY (D#) act only while held.
- [ ] HOLD off: releasing START stops. HOLD on: the rhythm latches; STOP, END or HOLD off stop it.
- [ ] RATE half / x2 while playing: bar lines stay with the project metronome.
- [ ] ACCENT 0 / 75 / 100 on a dense genre: ghosts audible, accents not clipping. ACCENT above 50 does not
      switch the player into stock hold.
- [ ] GEN 60 with VAR auto: the groove evolves and the arrangement moves through its sections.
- [ ] Project swing 50 % → 70 %: do Pulsar's offbeats swing? (If not, note it: `kGenreSwing` is the fallback.)

## Mutes and voices

- [ ] A tap on an upper-octave key mutes its group at once and the key turns dark; a tap brings it back.
- [ ] A MUTE key held longer than an eighth mutes only while held.
- [ ] A held MUTE key + DENS edits that group's density; DENS without a key edits all groups.
- [ ] Shift + a MUTE key switches that group to its second voice (ring around the key); again switches back.

## Sequencer and recording

- [ ] Record a phrase: START on step 1, a KICK mute on bar 3, unmute on bar 5. Playback repeats it exactly,
      twice in a row.
- [ ] A START note on step 1 of a looping pattern keeps the groove going without a double kick.

## Pulsar snapshot

- [ ] HOUSE var 3, play, stop; 16-step pattern; double-tap Record → a `pulsar: N bars` popup and the piano roll holds
      pad notes; with Pulsar removed the pattern plays the same groove.
- [ ] 64-step pattern with a dense rhythm and DENS +3 → `pulsar: N of 4 bars`, N whole bars written.
- [ ] Track step length 1/2 or 2x: the written part keeps its timing.
- [ ] A second voice set before the snapshot appears as its own pad (e.g. 56 instead of 55).
- [ ] Stock Undo restores the pattern's previous notes.

## Stability and saving

- [ ] 10 minutes of play with GEN 60 and VAR auto, switching pages and tracks: no glitches, the page stays fluid.
- [ ] Save **qa**, load **plain**, load **qa** again: Pulsar comes back with its controls (DENS and second voices
      start from zero, as documented).
