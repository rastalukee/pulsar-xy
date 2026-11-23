// SPDX-License-Identifier: MIT
// Pulsar snapshot: a double-tap on Record writes the Pulsar player's part into
// the selected track's pattern as pad notes (53..76) with velocities, replacing
// the pattern's notes in one undo step.
//
// The part is rendered, not recorded: Pulsar publishes the settings of the
// instance used last (machines/pulsar/snapshot.hpp), and this extension replays
// its engine from START on bar 1 for as many whole bars as fit the pattern's
// length and stock's 120 notes per pattern. The player and this extension link
// into one firmware module; the symbols come from the player's object. The
// Pulsar must stay on the build and, until the snapshot, on the track.
#include <opxy/extension.hpp>
#include <opxy/double_tap.hpp>
#include "../../machines/pulsar/snapshot.hpp"

namespace opxy { namespace extensions { namespace pulsarsnap {
namespace {
const u32 kCapacity = 120;        // stock's notes per pattern (note_container.hpp)
const u32 kRadius = 180;          // stock's same-pitch collision radius, at step length x1
const u32 kTickTicks = 8;         // pattern ticks per player tick at step length x1: 480 per step of 60
// The track's step length as stock indexes it (the project's step scale), as
// step ticks per 1/16 note: index 3 is x1, 1 is 2x (1/32 steps), 5 is 1/2 (1/8
// steps), 15 is 1/32. The SDK's adapter tests fix 3 as the default and halve
// recording deltas at 5.
const u8 kScaleNum[16] = {3, 2, 4, 1, 3, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1};
const u8 kScaleDen[16] = {1, 1, 3, 1, 4, 2, 3, 4, 5, 6, 7, 8, 9, 12, 16, 32};

DoubleTap tap;
Context previous;
pulsar::Rendered hits[kCapacity + 1];
Note notes[kCapacity];
char text[32];

void context(const Context& context) {
    if (!(context.recording == previous.recording) || context.playing != previous.playing) tap.cancel();
    previous = context;
}
void input_activity() { tap.cancel(); }

// A consistent copy of what Pulsar published; false when nothing was, or the
// player kept writing it.
bool snapshot(pulsar::Published& out) {
    const volatile pulsar::Published& p = pulsar::published;
    for (u32 attempt = 0; attempt < 4; ++attempt) {
        const u32 before = p.version;
        if (!before || (before & 1)) continue;
        for (u32 i = 0; i < 8; ++i) out.value[i] = p.value[i];
        out.mutes = p.mutes;
        out.alt = p.alt;
        out.core = p.core;
        out.dens_all = p.dens_all;
        for (u32 m = 0; m < 12; ++m) out.dens[m] = p.dens[m];
        if (p.version == before) { out.version = before; return true; }
    }
    return false;
}

// Player ticks to pattern ticks on this track.
u32 to_ticks(u32 tick, u32 scale) {
    const u32 num = kScaleNum[scale], den = kScaleDen[scale];
    return (tick * kTickTicks * num + den / 2) / den;
}
char* put(char* p, const char* s) { while (*s) *p++ = *s++; *p = 0; return p; }
char* put_num(char* p, u32 n) {
    char buffer[12];
    u32 len = 0;
    do { buffer[len++] = static_cast<char>('0' + n % 10); n /= 10; } while (n && len < 11);
    while (len) *p++ = buffer[--len];
    *p = 0;
    return p;
}

// Renders the part and writes it; one popup says what happened.
void write(const Context& context, const Actions& actions) {
    const RecordingContext& r = context.recording;
    pulsar::Published p;
    if (!snapshot(p)) { actions.notify("pulsar: play it first"); return; }
    if (!r.editable || r.track >= 8 || r.scale >= 16 || !r.length) { actions.notify("pulsar: no pattern here"); return; }
    const pulsar::Grid grid = pulsar::grid(p);
    const u32 bar = to_ticks(grid.bar, r.scale);
    const u32 fit = bar ? r.length / bar : 0;              // whole bars the pattern holds
    if (!fit) { actions.notify("pulsar: pattern too short"); return; }
    const u32 total = pulsar::render(p, fit * grid.bar, hits, kCapacity + 1);
    // Bars the stored hits cover completely: all of them, or those before the
    // bar holding the 121st hit.
    u32 bars = total > kCapacity ? hits[kCapacity].tick / grid.bar : fit;
    if (bars > fit) bars = fit;
    if (!bars) { actions.notify("pulsar: bar too busy"); return; }
    const u32 stored = total > kCapacity ? kCapacity : total;
    // Notes: a pad's hit lasts one step, or until its next hit. A hit within
    // stock's collision radius of the pad's previous note replaces it, as the
    // stock container would, so every note sent is a note written.
    const u32 radius = kRadius * kScaleNum[r.scale] / kScaleDen[r.scale];
    const u32 step = to_ticks(grid.step, r.scale);
    u32 count = 0;
    for (u32 i = 0; i < stored && hits[i].tick < bars * grid.bar; ++i) {
        const u32 position = to_ticks(hits[i].tick, r.scale);
        u32 previous_note = count;
        for (u32 j = count; j-- > 0;) if (notes[j].pitch == hits[i].pitch) { previous_note = j; break; }
        if (previous_note < count && position - static_cast<u32>(notes[previous_note].position) < radius) {
            for (u32 j = previous_note; j + 1 < count; ++j) notes[j] = notes[j + 1];
            --count;
        }
        if (count == kCapacity) break;   // cannot happen: the hits of these bars are at most 120
        Note& n = notes[count++];
        n.position = static_cast<i32>(position);
        n.length = step;
        n.pitch = hits[i].pitch;
        n.velocity = hits[i].velocity;
    }
    for (u32 i = 0; i < count; ++i)
        for (u32 j = i + 1; j < count; ++j)
            if (notes[j].pitch == notes[i].pitch) {
                const u32 gap = static_cast<u32>(notes[j].position - notes[i].position);
                if (gap < notes[i].length) notes[i].length = gap ? gap : 1;
                break;
            }
    if (!count) { actions.notify("pulsar: silent part"); return; }
    if (actions.replace_notes(context, r.track, notes, count) != count) { actions.notify("pulsar: not written"); return; }
    char* t = put(text, "pulsar: ");
    t = put_num(t, bars);
    if (bars < fit) { t = put(t, " of "); t = put_num(t, fit); }
    put(t, bars == 1 && fit == 1 ? " bar" : " bars");
    actions.notify(text);
}

void queued_control(const Context& context, const Control& control, const Actions& actions) {
    if (control.key != keys::record) { tap.cancel(); return; }
    if (!control.accepted) {
        // Still end the tap, or the next press would read as a key repeat.
        if (!control.pressed) tap.release(control.time);
        tap.cancel();
        return;
    }
    if (control.pressed) { tap.press(control.time, control.unmodified); return; }
    if (!tap.release(control.time)) return;
    write(context, actions);
}
}
extern constexpr Hooks hooks = Hooks()
    .with_context(context)
    .with_input_activity(input_activity)
    .with_queued_control(queued_control);
}}}
