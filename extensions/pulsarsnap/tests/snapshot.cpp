// SPDX-License-Identifier: MIT
// The snapshot end to end with the real Pulsar engine: a Pulsar driven as the
// SDK drives it publishes its settings; the extension's callbacks, driven as the
// runtime calls them with a fake action table, render the part and write it.
#include "../../../machines/pulsar/player.cpp"
#include "../extension.cpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

using namespace opxy;
using namespace opxy::extensions;
#define CHECK(value) do { if (!(value)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #value); return __LINE__; } } while (false)

namespace {
enum Slot { Rhythm, Var, Fill, Accent, Gen, Rate, Dens, Hold };
const u32 kChoices[8] = {pulsar::data::kGenres, pulsar::data::kMaxVars + 1, 5, 5, 6, 3, 255, 2};
u32 G(const char* name) {   // rhythms by name: the RHYTHM order changes as the pools grow
    for (u32 i = 0; i < pulsar::data::kGenres; ++i) if (std::strcmp(pulsar::data::genres[i].name, name) == 0) return i;
    std::abort();
}
i32 word(u32 choice, u32 count) { const i32 bucket = 0x7fffffff / static_cast<i32>(count); return static_cast<i32>(choice) * bucket + bucket / 2; }

u32 replaces, popups, written_track, written_count, refuse, partial;
Note written[120];
char popup[32];
u32 replace(const Context&, u32 track, const Note* notes, u32 count) {
    if (refuse) return 0;
    ++replaces;
    written_track = track;
    written_count = count;
    for (u32 i = 0; i < count && i < 120; ++i) written[i] = notes[i];
    return partial ? count - 1 : count;
}
u32 insert(const Context&, u32, const Note*, u32) { return 0; }
void notify(const char* text) { ++popups; std::strncpy(popup, text, 31); popup[31] = 0; }
const Actions actions = {insert, notify, replace};

Context context(u32 steps = 16, u32 scale = 3, bool editable = true, u32 pattern = 2) {
    Context c = {};
    c.recording = {1, pattern, 3, steps * 480, scale, 0, editable, editable};
    c.playing = false;
    return c;
}
Time now;
void key(const Context& c, bool pressed, bool accepted = true, bool unmodified = true, Time elapsed = 50000) {
    now += elapsed;
    const Control control = {keys::record, pressed, accepted, unmodified, now};
    pulsarsnap::hooks.queued_control(c, control, actions);
}
void double_tap(const Context& c) {
    pulsarsnap::hooks.context(c);
    key(c, true); key(c, false); key(c, true); key(c, false);
}
bool said(const char* text) { return std::strcmp(popup, text) == 0; }

// A Pulsar on a track, as the SDK drives it: controls, keys and update drains.
struct Player {
    pulsar::State s = {};
    opxy::player::Controls c = {{0, 0, 0, 0, 0, 0, 0, 0}, 53, 0};
    Player() { set(Fill, 0); set(Accent, 3); set(Gen, 0); set(Rate, 1); set(Dens, 127); set(Hold, 1); }
    void set(u32 slot, u32 choice) { c.value[slot] = word(choice, kChoices[slot]); }
    void drain() { opxy::player::Update u; for (u32 i = 0; i < 8 && pulsar::update(s, c, u); ++i) {} }
    void press(u32 note) { opxy::player::Plan plan; pulsar::press(s, c, note, 100, plan); drain(); }
    void release(u32 note) { pulsar::release(s, note); drain(); }
    void play(u32 ticks) { press(53); release(53); while (ticks--) drain(); }
};

// What stock keeps of a rendered span: hits within the radius of the pad's
// previous one replace it. Independent of the extension's own bookkeeping.
u32 kept(const pulsar::Rendered* hits, u32 count, u32 bar_ticks, u32 bars, u32 per_tick, u32 radius) {
    std::vector<i32> last(128, -100000);
    u32 n = 0;
    for (u32 i = 0; i < count && hits[i].tick < bars * bar_ticks; ++i) {
        const i32 position = static_cast<i32>(hits[i].tick * per_tick);
        if (position - last[hits[i].pitch] >= static_cast<i32>(radius)) ++n;
        last[hits[i].pitch] = position;
    }
    return n;
}
pulsar::Rendered all[4096];
}

int main() {
    // Nothing published since the firmware started: a double-tap writes nothing.
    pulsar::published = pulsar::Published();
    double_tap(context());
    CHECK(replaces == 0 && popups == 1 && said("pulsar: play it first"));

    // A HOUSE groove played for two bars, then the gesture on a 16-step pattern:
    // one bar of pad notes, in order, one step long at most, the player's velocities.
    Player house;
    house.set(Rhythm, G("HOUSE")); house.set(Var, 2); house.set(Accent, 4);
    house.s.mutes = 1u << 2;   // CLAP muted
    house.play(960 * 2);
    CHECK(pulsar::published.version && pulsar::published.mutes == 1u << 2);
    double_tap(context(16));
    CHECK(replaces == 1 && popups == 2 && said("pulsar: 1 bar") && written_track == 3);
    const u32 total = pulsar::render(pulsar::published, 960, all, 4096);
    CHECK(written_count == kept(all, total, 960, 1, 8, 180) && written_count >= 12);   // GROOVE A: 4 kicks, 4 open and 8 closed hats
    for (u32 i = 0; i < written_count; ++i) {
        const Note& n = written[i];
        CHECK(n.pitch >= 53 && n.pitch <= 76 && n.pitch != 58 && n.velocity >= 1 && n.velocity <= 127);
        CHECK(n.position >= 0 && n.position < 16 * 480 && n.position % 8 == 0 && n.length >= 1 && n.length <= 480);
        if (i) CHECK(n.position >= written[i - 1].position);
        for (u32 j = i + 1; j < written_count; ++j)
            if (written[j].pitch == n.pitch) {
                CHECK(static_cast<u32>(written[j].position - n.position) >= 180);
                CHECK(n.length <= static_cast<u32>(written[j].position - n.position));
                break;
            }
    }
    // Every hit of the span is a note, unless a later hit of its pad replaced it.
    for (u32 i = 0; i < total; ++i) {
        bool found = false;
        for (u32 j = 0; j < written_count && !found; ++j)
            found = written[j].pitch == all[i].pitch && written[j].position == static_cast<i32>(all[i].tick * 8) && written[j].velocity == all[i].velocity;
        bool replaced = false;
        for (u32 k = i + 1; k < total && !replaced; ++k) replaced = all[k].pitch == all[i].pitch && (all[k].tick - all[i].tick) * 8 < 180;
        CHECK(found || replaced);
    }
    CHECK(written[0].position == 0 && written[0].pitch == 53);   // the kick on the one

    // A 64-step pattern holds four bars; a busy part (R&B hats on every 16th,
    // density +3) exceeds 120 notes, so only the bars that fit are written, whole.
    Player busy;
    busy.set(Rhythm, G("R & B"));
    busy.s.dens_all = 3;
    busy.play(960 * 4 + 7);
    const u32 four = pulsar::render(pulsar::published, 960 * 4, all, 4096);
    CHECK(four > 120);
    const u32 bars = all[120].tick / 960;
    CHECK(bars >= 1 && bars < 4);
    double_tap(context(64));
    CHECK(replaces == 2 && written_count <= 120 && written_count == kept(all, four, 960, bars, 8, 180));
    char expected[32];
    std::snprintf(expected, sizeof expected, "pulsar: %u of 4 bars", bars);
    CHECK(said(expected));
    for (u32 i = 0; i < written_count; ++i) CHECK(written[i].position < static_cast<i32>(bars * 7680));
    CHECK(written[written_count - 1].position >= static_cast<i32>((bars - 1) * 7680));
    // The same part on a pattern of two bars: both, whole.
    double_tap(context(32));
    CHECK(replaces == 3 && said("pulsar: 2 bars") && written_count == kept(all, four, 960, 2, 8, 180));

    // Step length: at 1/2 (index 5, 1/8 steps) a player tick is four pattern
    // ticks and a bar 3840, so 16 steps hold two bars; at 2x (index 1) a bar
    // needs 32 steps. RATE 1/2 doubles the bar on the player's side.
    house.play(10);
    double_tap(context(16, 5));
    CHECK(replaces == 4 && said("pulsar: 2 bars") && written_count == kept(all, pulsar::render(pulsar::published, 960 * 2, all, 4096), 960, 2, 4, 90));
    for (u32 i = 0; i < written_count; ++i) CHECK(written[i].position % 4 == 0 && written[i].position < 7680 && written[i].length <= 240);
    double_tap(context(16, 1));
    CHECK(replaces == 4 && said("pulsar: pattern too short"));
    double_tap(context(32, 1));
    CHECK(replaces == 5 && said("pulsar: 1 bar") && written[written_count - 1].position < 15360 && written[1].position % 16 == 0);
    house.set(Rate, 0);
    house.play(10);
    double_tap(context(16));
    CHECK(replaces == 5 && said("pulsar: pattern too short"));
    double_tap(context(32));
    CHECK(replaces == 6 && said("pulsar: 1 bar") && written[written_count - 1].position >= 7680);
    house.set(Rate, 1);
    house.play(10);

    // No editable pattern, a refused or partial write: a popup, nothing else.
    double_tap(context(16, 3, false));
    CHECK(replaces == 6 && said("pulsar: no pattern here"));
    refuse = 1; double_tap(context(16)); refuse = 0;
    CHECK(replaces == 6 && said("pulsar: not written"));
    partial = 1; double_tap(context(16)); partial = 0;
    CHECK(replaces == 7 && said("pulsar: not written"));

    // Everything muted: nothing to write.
    Player quiet;
    quiet.s.mutes = 0xfff;
    quiet.play(100);
    double_tap(context(16));
    CHECK(replaces == 7 && said("pulsar: silent part"));
    house.play(10);

    // The gesture: a chord, an unaccepted release, a context change or live
    // input between the taps never writes; a clean pair afterwards does.
    const u32 before = replaces;
    key(context(), true, true, false); key(context(), false); key(context(), true, true, false); key(context(), false);
    CHECK(replaces == before);
    key(context(), true); key(context(), false, false);
    key(context(), true); key(context(), false);
    pulsarsnap::hooks.context(context(16, 3, true, 5));
    key(context(16, 3, true, 5), true); key(context(16, 3, true, 5), false);
    CHECK(replaces == before);
    pulsarsnap::hooks.context(context());
    key(context(), true); key(context(), false);
    pulsarsnap::hooks.input_activity();
    key(context(), true); key(context(), false);
    CHECK(replaces == before);
    now += 1000000;   // the pending tap expires
    double_tap(context());
    CHECK(replaces == before + 1 && said("pulsar: 1 bar"));
    // Only one popup per gesture, and none without a gesture.
    const u32 said_before = popups;
    now += 1000000;
    key(context(), true); key(context(), false);
    CHECK(popups == said_before);

    std::printf("pulsarsnap: snapshot OK (%u notes in the last take)\n", written_count);
    return 0;
}
