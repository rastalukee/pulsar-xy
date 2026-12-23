// SPDX-License-Identifier: MIT
// Pulsar's side of the snapshot extension (extensions/pulsarsnap): what the
// player publishes about the Pulsar used last, and the renderer that replays
// its part from START with the same engine the track hears. The player and the
// extension are separate compilation units of one firmware module; these
// symbols have external linkage and player.cpp defines them. A host test of the
// extension includes player.cpp to get them.
#pragma once
#include <opxy/core/Types.hpp>

namespace pulsar {

// The settings a part depends on, as the last active Pulsar saw them: its
// eight control words (RHYTHM, VAR, FILL, ACCENT, GEN, RATE, DENS, HOLD) and the
// State the controls do not carry (mutes, CORE, densities). `version` is a
// sequence lock: odd while the player writes, 0 until a Pulsar has published.
struct Published {
    opxy::u32 version;
    opxy::i32 value[8];
    opxy::u16 mutes;
    opxy::u16 alt;             // bit per group: it plays its second voice (Shift + MUTE key)
    opxy::u8 core;
    signed char dens_all;
    signed char dens[12];
};
extern Published published;

// A hit of the rendered part: a player tick from START (240 per quarter note at
// RATE x1), its pad and velocity. Hits come in tick order.
struct Rendered {
    opxy::u32 tick;
    opxy::u8 pitch, velocity;
};
// The grid of a published part in player ticks: one step and one bar at its
// RATE (a bar at RATE 1/2 spans two project bars).
struct Grid {
    opxy::u32 step, bar;
};
Grid grid(const Published& p);
// Replays the part from START for `ticks` player ticks, with the published
// settings, as if START were pressed on a bar line and held: the same hits,
// velocities and chances the track would hear live. Returns how many hits the
// part has in that span; at most `capacity` of them, the earliest, are stored.
opxy::u32 render(const Published& p, opxy::u32 ticks, Rendered* out, opxy::u32 capacity);

}  // namespace pulsar
