// SPDX-License-Identifier: MIT
// Pulsar's logic against a model of the SDK's record store and stock step:
// tick counting, drain detection, HOLD, fills, mutes, rolls, straight timing, rate,
// the arrangement, the ending and the screen. Run by sdk.py test.
#include "../player.cpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#define require(...) do { if (!(__VA_ARGS__)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #__VA_ARGS__); std::abort(); } } while (0)
using namespace opxy;
using namespace opxy::player;
namespace D = pulsar::data;
namespace {
// Feed the same modifier word as the SDK preview adapter.
void set_shift(opxy::player::Controls& controls, opxy::u32 word) {
    static_assert(sizeof(controls.shift) == sizeof(word));
    std::memcpy(&controls.shift, &word, sizeof(word));
}

enum Slot { Rhythm, Var, Fill, Accent, Gen, Rate, Dens, Hold };
const u32 kChoices[8] = {D::kGenres, D::kMaxVars + 1, 5, 5, 6, 3, 255, 2};
const u32 kAuto = D::kMaxVars;   // VAR auto
// Rhythms by name: the RHYTHM order changes as the pools grow.
u32 G(const char* name) {
    for (u32 i = 0; i < D::kGenres; ++i) if (std::strcmp(D::genres[i].name, name) == 0) return i;
    std::fprintf(stderr, "no rhythm %s\n", name);
    std::abort();
}
i32 word(u32 choice, u32 count) { const i32 bucket = 0x7fffffff / static_cast<i32>(count); return static_cast<i32>(choice) * bucket + bucket / 2; }
const u32 F = 53;  // the keyboard's lowest key: START
// Lower row tap, upper row hold: F START, F# BREAK, G STOP, G# DROP, A FILL, A# ROLL, B BUILD, C CORE, C# STUT, D CRASH, D# VARY, E END.
enum Key { START = 53, BREAK, STOP, DROP, FILL, ROLL, BUILD, CORE, STUT, CRASH, VARY, END, MUTE_BD = 65, MUTE_SD, MUTE_CP, MUTE_RIM, MUTE_CH, MUTE_OH, MUTE_CY };
enum Bit { bSTART = 0, bBREAK, bSTOP, bDROP, bFILL, bROLL, bBUILD, bCORE, bSTUT, bCRASH, bVARY, bEND, bMUTE0 };
const u32 bNEEDLE_RETRO = 24, bNEEDLE_MODERN = 25;   // the dial's needles: optional dots beyond the keys
const u32 kRetroLamp = 1u << bNEEDLE_RETRO, kModernLamp = 1u << bNEEDLE_MODERN, kPool = kRetroLamp | kModernLamp;
enum Pad { BD = 53, BD2 = 54, SD = 55, SD2 = 56, RIM = 57, CP = 58, CH = 61, CH2 = 62, OH = 63, RIDE = 66, CR = 68 };

struct Sound { u32 at; bool on; u32 pitch, velocity; };
struct Tone { i32 delay; u8 pitch, velocity; };
struct Record { u32 count, root; Tone tones[8]; };

// The SDK's player_store and the stock step, as docs/abi-1.2.1.md describes them.
struct Rig {
    pulsar::State s = {};
    Controls c = {{0, 0, 0, 0, 0, 0, 0, 0}, F, 0};
    Record records[8] = {};
    u32 held = 0, at = 0, updates = 0, empties = 0;
    std::vector<Sound> sounds;
    std::vector<Update> log;
    Rig() { set(Fill, 2); set(Accent, 3); set(Gen, 0); set(Rate, 1); set(Dens, 127); set(Hold, 1); }
    void set(u32 slot, u32 choice) { c.value[slot] = word(choice, kChoices[slot]); }
    void stock_release(u32 root) {
        for (u32 i = 0; i < held; ++i) {
            Record& r = records[i];
            if (!r.count || r.root != root) continue;
            for (u32 j = 0; j < r.count; ++j) if (r.tones[j].delay < 0) sounds.push_back({at, false, r.tones[j].pitch, 0});
            r.count = 0;
        }
    }
    void append(Record& r, const Plan& plan) {
        for (u32 i = 0; i < plan.count && r.count < 8; ++i) {
            bool exists = false;
            for (u32 j = 0; j < r.count; ++j) if (r.tones[j].pitch == plan.tones[i].pitch) exists = true;
            if (exists) continue;
            r.tones[r.count++] = Tone{static_cast<i32>(plan.tones[i].delay), plan.tones[i].pitch, plan.tones[i].velocity};
        }
    }
    void store(u32 root, const Plan& plan, bool existing_only, bool add) {
        require(plan.count <= 8);
        for (u32 i = 0; i < plan.count; ++i) require(plan.tones[i].pitch <= 127 && plan.tones[i].velocity <= 127);
        u32 found = 8, empty = 8;
        for (u32 i = 0; i < held; ++i) {
            if (records[i].count && records[i].root == root) found = i;
            if (!records[i].count) empty = i;
        }
        if (existing_only && found == 8) return;
        if (found != 8 && !add) stock_release(root);
        if (!plan.count) { ++empties; return; }
        if (found == 8) { found = empty != 8 ? empty : held; require(found < 8); records[found].count = 0; }
        records[found].root = root;
        append(records[found], plan);
        if (found == held) ++held;
    }
    void drain() {
        Update u;
        for (u32 i = 0; i < 8 && pulsar::update(s, c, u); ++i) {
            ++updates;
            log.push_back(u);
            store(u.root, u.plan, true, u.mode == opxy::player::UpdateMode::Add);
        }
    }
    bool press(u32 note, u32 velocity = 100) {
        Plan plan;
        if (!pulsar::press(s, c, note, velocity, plan)) return false;
        if (plan.count) store(note, plan, false, false);
        drain();
        return true;
    }
    bool release(u32 note) {
        const bool control = pulsar::release(s, note);
        if (!control) stock_release(note);
        drain();
        return control;
    }
    // One stock step: the SDK drains updates first, then stock plays the records.
    void step() {
        drain();
        u32 kept = 0;
        for (u32 i = 0; i < held; ++i) { if (!records[i].count) continue; if (kept != i) records[kept] = records[i]; ++kept; }
        for (u32 i = kept; i < held; ++i) records[i] = Record{};
        held = kept;
        for (u32 i = 0; i < held; ++i)
            for (u32 j = 0; j < records[i].count; ++j) {
                Tone& t = records[i].tones[j];
                if (t.delay == 0) sounds.push_back({at, true, t.pitch, t.velocity});
                if (t.delay >= 0) --t.delay;
            }
        ++at;
    }
    void steps(u32 n) { while (n--) step(); }
    u32 live() { u32 n = 0; for (u32 i = 0; i < held; ++i) if (records[i].count) ++n; return n; }
    std::vector<u32> ons(u32 pitch, u32 from = 0) {
        std::vector<u32> out;
        for (const Sound& x : sounds) if (x.on && x.pitch == pitch && x.at >= from) out.push_back(x.at);
        return out;
    }
    u32 count(u32 pitch, u32 from, u32 to) {
        u32 n = 0;
        for (const Sound& x : sounds) if (x.on && x.pitch == pitch && x.at >= from && x.at < to) ++n;
        return n;
    }
    std::string text() { pulsar::Page d = {}; pulsar::compose(s, c, d); return *d.right ? std::string(d.left) + " " + d.right : std::string(d.left); }
    std::string left() { pulsar::Page d = {}; pulsar::compose(s, c, d); return d.left; }
    std::string right() { pulsar::Page d = {}; pulsar::compose(s, c, d); return d.right; }
    bool fits() { pulsar::Page d = {}; pulsar::compose(s, c, d); return std::strlen(d.left) <= 23 && std::strlen(d.right) <= 23; }
    std::string value(u32 i) { pulsar::Page d = {}; pulsar::compose(s, c, d); return d.values[i]; }
    u32 lit() { pulsar::Page d = {}; pulsar::compose(s, c, d); return d.lit; }
    u32 play() { return lit() & 0xfffu; }            // PLAY lamps
    u32 pool() { return lit() & kPool; }
    u32 first() { return lit() >> bMUTE0 & 0xfffu; }          // MUTE keys drawn light: the group plays (Shift: first voice)
    bool says(const char* s_) { return text().find(s_) != std::string::npos; }
};

void data_integrity() {
    require(D::kGenres - D::kRetroGenres == 33 && D::kRetroGenres >= 38);
    for (u32 g = 0; g < D::kGenres; ++g) {
        const D::Genre& genre = D::genres[g];
        require(std::strlen(genre.label) <= 7 && std::strlen(genre.name) <= 12);
        require(genre.mode == (g < D::kRetroGenres ? D::kRetro : D::kModern));
        require(genre.metre < D::kMetres);
        const D::Metre& m = D::metres[genre.metre];
        u32 sum = 0;
        for (u32 i = 0; i < m.groups; ++i) { require(m.len[i] >= 2 && m.len[i] <= 6); sum += m.len[i]; }
        require(m.steps == genre.spb && sum == genre.spb && m.groups == genre.beats && m.groups <= 6);
        require(m.tps * 2 <= 255 && (m.tps == 60 || m.tps == 80));   // Hit.offset is u8 at RATE 1/2
        require(genre.vars >= 2 && genre.vars <= D::kMaxVars && genre.fills <= D::kMaxFills);
        require(std::strlen(genre.code) >= 1 && std::strlen(genre.code) <= 4);
        require(genre.first_var + genre.vars <= D::kPatterns && genre.first_fill + genre.fills <= D::kPatterns);
        for (u32 p = 0; p < genre.vars + genre.fills; ++p) {
            const D::Pattern& pattern = D::patterns[(p < genre.vars ? genre.first_var : genre.first_fill - genre.vars) + p];
            require(pattern.bars >= 1 && pattern.bars <= 2 && pattern.lanes <= 8);
            require(pattern.first_lane + pattern.lanes <= D::kLanes);
            for (u32 l = 0; l < pattern.lanes; ++l) {
                const D::Lane& lane = D::lanes[pattern.first_lane + l];
                require(lane.voice < D::kVoices);
                const u32 n = pattern.bars * genre.spb;
                require(lane.offset + n <= D::kSteps);
                for (u32 i = 0; i < n; ++i) require(std::strchr(".xXgrtf", D::steps[lane.offset + i]) != nullptr);
            }
        }
    }
    for (u32 v = 0; v < D::kVoices; ++v) require(D::voices[v].pad >= 53 && D::voices[v].pad <= 76 && D::voices[v].group < 12);
    require(sizeof(pulsar::State) <= state_bytes);
}

void clock_and_drains() {
    Rig r;  // ROCK 1: kick X... .... X.x. ...., snare .... X... .... X..., chh x.x. ...
    require(r.press(START));
    require(r.live() == 1);
    require(r.text().substr(0, 11) == "ROCK 1 A 00");
    r.step();  // tick 0: the plan's tones sound
    require(r.ons(BD) == std::vector<u32>{0} && r.ons(CH) == std::vector<u32>{0});
    // Taps on mute keys between steps are event drains, never ticks.
    r.press(MUTE_RIM); r.release(MUTE_RIM); r.press(MUTE_RIM); r.release(MUTE_RIM);
    r.steps(960);
    require(r.ons(SD) == std::vector<u32>{240, 720});                       // 16ths of 60 steps
    require(r.ons(BD) == std::vector<u32>{0, 480, 600, 960});
    require(r.ons(CH) == std::vector<u32>{0, 120, 240, 360, 480, 600, 720, 840, 960});
    require(r.live() == 1 && r.empties == 0);
    for (const Update& u : r.log) require(u.plan.count >= 1 && u.plan.count <= 8 && u.mode == opxy::player::UpdateMode::Replace && u.root == START);
}

void hold_and_stop() {
    Rig latched;
    latched.press(START);
    require(latched.release(START) == true);      // HOLD: the record stays
    latched.steps(300);
    require(latched.ons(SD) == std::vector<u32>{240});
    latched.press(STOP); latched.release(STOP);
    require(latched.empties == 1 && latched.live() == 0 && !latched.s.running);
    latched.steps(300);
    require(latched.ons(SD).size() == 1);
    require(latched.text().substr(0, 26) == "RETRO 01/45 ROCK 1 120 4/4");

    Rig momentary;
    momentary.set(Hold, 0);
    momentary.press(START);
    momentary.steps(250);
    require(momentary.ons(SD) == std::vector<u32>{240});
    require(momentary.release(START) == false);   // no HOLD: stock ends the record with the key
    require(momentary.live() == 0 && !momentary.s.running);
    momentary.steps(600);
    require(momentary.ons(SD).size() == 1 && momentary.empties == 0);

    Rig off;  // HOLD switched off while latched: the rhythm ends
    off.press(START); off.release(START);
    off.steps(100);
    off.set(Hold, 0);
    off.steps(2);
    require(off.empties == 1 && off.live() == 0 && !off.s.running);

    Rig restart;  // START again: early in the bar the bar restarts, late the next bar begins
    restart.press(START); restart.release(START);
    restart.steps(100);  // step 1
    restart.press(START); restart.release(START);
    require(restart.s.step == 0 && restart.s.bar == 0);
    restart.steps(700);  // step 11
    restart.press(START); restart.release(START);
    require(restart.s.step == 0 && restart.s.bar == 1 && restart.live() == 1);
}

void dummy_tone() {
    Rig r;  // REGGAE: nothing on step 1
    r.set(Rhythm, G("REGGAE"));
    Plan plan;
    require(pulsar::press(r.s, r.c, START, 100, plan));
    require(plan.count == 1 && plan.tones[0].pitch == 127 && plan.tones[0].delay == 65535);
}

void fills_and_ending() {
    Rig r;
    r.press(START); r.release(START);
    r.steps(100);
    r.press(FILL); r.release(FILL);
    require(r.lit() >> bFILL & 1);   // FILL lit while queued
    r.steps(480 - 100);  // step 8: the fill takes the second half
    require(r.s.fill_active && r.s.step == 8);
    const std::string during = r.text();
    require(during.find("ROCK 1 ") == 0 && during.find(" A ") == std::string::npos);
    r.steps(480);
    require(!r.s.fill_active && r.s.bar == 1);  // the next bar is plain again
    // FILL every 4 bars: bar 4 is a fill without a key press.
    Rig every;
    every.press(START); every.release(START);
    bool filled = false;
    for (u32 bar = 0; bar < 4; ++bar) { every.steps(960); if (every.s.bar == 3 && every.s.fill_active) filled = true; }
    require(filled);
    // END under HOLD ends the latched rhythm too (pulsar-016): lit, a fill, the last hit, silence.
    Rig latched;
    latched.press(START); latched.release(START);
    latched.steps(100);
    latched.press(END);
    require(latched.s.end_queued && (latched.lit() >> bEND & 1));
    latched.release(END);
    latched.steps(1920);
    require(!latched.s.running && latched.live() == 0);
    // END without HOLD (START held): a fill, then one kick and crash on the next downbeat and silence.
    Rig end;
    end.set(Hold, 0);
    end.press(START);
    end.steps(100);
    end.press(END); end.release(END);
    end.steps(380);
    require(end.s.fill_active && end.s.ending);
    end.steps(480);
    require(end.s.ending_bar && end.s.step == 0);
    const u32 downbeat = end.at;
    end.steps(5);
    require(end.count(BD, downbeat, downbeat + 1) == 1 && end.count(CR, downbeat, downbeat + 1) == 1);
    require(end.empties == 1 && end.live() == 0 && !end.s.running);
}

void mutes_and_holds() {
    Rig r;
    r.press(START); r.release(START);
    r.step();                              // the plan's kick has sounded
    r.press(MUTE_BD);                      // a press mutes at once (a recorded note mutes on its step)
    require(r.s.mutes == 1u << 0 && !r.says(" M:") && r.first() == 0xffeu);   // the key goes dark; the line names no mute (1.1.1)
    r.release(MUTE_BD);
    const u32 from = r.at;
    r.steps(960);
    require(r.count(BD, from, from + 960) == 0 && r.count(SD, from, from + 960) == 2);
    require((r.s.mutes & 1u) && r.first() == 0xffeu);   // KICK still muted
    r.press(MUTE_BD); r.release(MUTE_BD);  // a tap unmutes
    require(r.s.mutes == 0);
    r.press(MUTE_SD);                      // held longer than an eighth: momentary
    r.steps(130);
    require(r.s.mutes == 1u << 1);
    r.release(MUTE_SD);
    require(r.s.mutes == 0 && !r.says(" M:"));
    // A mute note on the bar line silences that downbeat's kick.
    r.steps(960 - r.at % 960 - 1);
    require(r.s.step == 15 && r.s.tick == 59);
    r.press(MUTE_BD);
    const u32 downbeat = r.at;
    r.steps(3);
    require(r.count(BD, downbeat, downbeat + 3) == 0);
    r.release(MUTE_BD);
    // DENS: turned alone it moves every group; with HAT held only HAT, and the
    // first detent undoes the hold's mute toggle.
    Rig dens;
    dens.set(Rhythm, G("R & B"));   // R&B: hats on every 16th
    dens.press(START); dens.release(START);
    dens.steps(2);
    dens.set(Dens, 126); dens.steps(1);
    require(dens.s.dens_all == -1);
    dens.press(MUTE_CH);
    require(dens.s.mutes == 1u << 4);       // until the knob turns, the press is a mute
    dens.steps(1);
    dens.set(Dens, 123); dens.steps(200);   // three detents down while held
    require(dens.s.dens[4] == -3 && dens.s.dens_all == -1);
    require(dens.s.mutes == 0 && !dens.says(" M:"));   // editing: the toggle is undone
    dens.release(MUTE_CH);
    require(dens.s.mutes == 0);             // and the release changes nothing
    require(dens.value(6) == "-1");
    dens.press(MUTE_CH);
    require(dens.value(6) == "HH-3");
    dens.set(Dens, 124); dens.steps(1);
    dens.release(MUTE_CH);
    require(dens.s.dens[4] == -2 && dens.s.mutes == 0);
    dens.set(Dens, 121); dens.steps(1);     // nothing held: ALL moves, HAT keeps its own
    require(dens.s.dens_all == -3 && dens.s.dens[4] == -2 && dens.s.mutes == 0 && dens.value(6) == "-3");
    const u32 thin = dens.at;
    dens.steps(960 * 4);
    require(dens.count(CH, thin, thin + 960 * 4) < 40);    // 64 sixteenths, most dropped
    // CORE: only kick, snare and closed hat, a toggle on a lower-row key (C).
    Rig core;
    core.set(Rhythm, G("DISCO 1"));  // DISCO 1 has an open hat
    core.press(START); core.release(START);
    core.steps(960);
    require(core.count(OH, 0, 960) > 0);
    core.press(CORE); core.release(CORE);
    require(core.lit() >> bCORE & 1);      // CORE lit while on
    core.steps(960);
    require(core.count(OH, 960, 1920) == 0 && core.count(BD, 960, 1920) == 4);
    core.press(CORE); core.release(CORE);
    require(!(core.lit() >> bCORE & 1));
    core.steps(960);
    require(core.count(OH, 1920, 2880) > 0);
    // BREAK: no kick while held, a crash on the beat after the release.
    Rig brk;
    brk.press(START); brk.release(START);
    brk.press(BREAK);
    brk.steps(960);
    require(brk.count(BD, 1, 960) == 0 && brk.count(CH, 1, 960) > 0);
    brk.release(BREAK);
    const u32 released = brk.at;
    brk.steps(240);
    require(brk.count(CR, released, released + 240) == 1 && brk.count(BD, released, released + 240) >= 1);
    // DROP: kick only.
    Rig drop;
    drop.press(START); drop.release(START);
    drop.press(DROP);
    drop.steps(960);
    require(drop.count(SD, 1, 960) == 0 && drop.count(CH, 1, 960) == 0 && drop.count(BD, 1, 960) >= 2);
}

void rolls_straight_rate() {
    Rig roll;
    roll.press(START); roll.release(START);
    roll.press(ROLL);
    roll.steps(121);
    require(roll.count(CH, 1, 121) == 3);  // two hats per 16th from step 2 (step 1 was built before the key)
    require(roll.ons(CH, 1) == std::vector<u32>{60, 90, 120});
    roll.release(ROLL);
    Rig swing;  // no own swing: odd 16ths sit on the grid (the OP-XY's swing is the project's)
    swing.set(Rhythm, G("TECH HOUSE"));  // TECH HOUSE carried an 8% swing of its own before
    swing.press(START); swing.release(START);
    swing.steps(500);
    for (u32 x : swing.ons(CH)) require(x % 60 == 0);
    swing.set(Rhythm, G("R & B"));  // R&B: hats on every 16th
    swing.press(START); swing.release(START);
    const u32 from = swing.at;
    swing.steps(250);
    require(swing.ons(CH, from) == std::vector<u32>{from, from + 60, from + 120, from + 180, from + 240});
    Rig fast;
    fast.set(Rate, 2);
    fast.press(START); fast.release(START);
    fast.steps(500);
    require(fast.ons(SD) == std::vector<u32>{120, 360});   // x2: 30 steps per 16th
    Rig shuffle;
    shuffle.set(Rhythm, G("SHUFFLE"));  // SHUFFLE: 12 steps of 80, snare on steps 3 and 9
    shuffle.press(START); shuffle.release(START);
    shuffle.steps(1000);
    require(shuffle.ons(SD) == std::vector<u32>{240, 720});
    require(shuffle.value(0) == "SHFL" && shuffle.text().find("SHUFFLE A 00") == 0);
}

void stutter() {
    Rig r;
    r.press(START); r.release(START);
    r.steps(300);  // step 5, beat 2
    r.press(STUT);
    r.steps(960);
    require(r.s.step >= 4 && r.s.step < 8 && r.s.bar == 0);   // the bar stands still
    r.release(STUT);
    r.steps(2);
    // Released: the clock is where the project is (step 5 of the bar from 960),
    // the bar under STUT counts as one.
    require(r.s.bar == 1 && r.s.step == 5 && r.at % 960 == r.s.step * 60u + r.s.tick);
    r.steps(958);
    require(r.s.bar == 2 && r.count(BD, 1920, 1921) == 1);
}

// RATE changed mid-bar, at several points of the bar: Pulsar's bar lines stay
// on multiples of its bar from START (960 at x1, 1920 at 1/2, 480 at x2), with
// the kick on every one and the snare on every backbeat.
void rate_alignment() {
    auto grid_ok = [](Rig& r, u32 from, u32 to, u32 bar) {
        // ROCK 1: kick on steps 0, 8, 10; snare on 4, 12 (of 16).
        for (u32 x : r.ons(BD, from)) if (x < to) require(x % bar == 0 || x % bar == bar / 2 || x % bar == bar * 10 / 16);
        for (u32 x : r.ons(SD, from)) if (x < to) require(x % bar == bar / 4 || x % bar == bar * 3 / 4);
        for (u32 line = (from + bar - 1) / bar * bar; line + bar <= to; line += bar) {
            require(r.count(BD, line, line + 1) == 1);
            require(r.count(SD, line + bar / 4, line + bar / 4 + 1) == 1 && r.count(SD, line + bar * 3 / 4, line + bar * 3 / 4 + 1) == 1);
        }
    };
    const u32 points[] = {100, 300, 500, 700, 950};
    for (u32 at : points) {
        Rig r;
        r.set(Fill, 0);
        r.press(START); r.release(START);
        r.steps(at);
        r.set(Rate, 0); r.steps(1);                       // 1/2: a bar of 1920
        u32 from = (r.at + 1919) / 1920 * 1920;
        r.steps(from - r.at + 1920 * 2);
        grid_ok(r, from, r.at, 1920);
        r.steps(at);
        r.set(Rate, 1); r.steps(1);                       // x1 again
        from = (r.at + 959) / 960 * 960;
        r.steps(from - r.at + 960 * 2);
        grid_ok(r, from, r.at, 960);
        r.steps(at % 480);
        r.set(Rate, 2); r.steps(1);                       // x2: a bar of 480
        from = (r.at + 479) / 480 * 480;
        r.steps(from - r.at + 480 * 4);
        grid_ok(r, from, r.at, 480);
        require(r.at % 480 == r.s.step * 30u + r.s.tick);
        r.set(Rate, 0); r.steps(1);                       // x2 -> 1/2: the bar of 1920 from the last multiple
        from = (r.at + 1919) / 1920 * 1920;
        r.steps(from - r.at + 1920 * 2);
        grid_ok(r, from, r.at, 1920);
        require(r.at % 1920 == r.s.step * 120u + r.s.tick);
    }
    // A triplet rhythm at RATE 1/2: 12 steps of 160, snare on steps 3 and 9.
    Rig t;
    t.set(Rhythm, G("SHUFFLE")); t.set(Fill, 0);
    t.press(START); t.release(START);
    t.steps(333);
    t.set(Rate, 0);
    t.steps(1920 * 3 - 333);
    require(t.count(SD, 1920, 1920 * 3) == 4);
    for (u32 x : t.ons(SD, 1920)) require(x % 1920 == 480 || x % 1920 == 1440);
    require(t.count(BD, 1920, 1921) == 1 && t.count(BD, 3840, 3841) == 1);
}

// The settings reach the snapshot extension: on a tick with changed encoders,
// after every key, every tick while running; never torn (an even version).
void publication() {
    pulsar::published = pulsar::Published();
    Rig r;
    r.set(Rhythm, G("HOUSE")); r.set(Var, 2);
    r.steps(3);
    const pulsar::Published& p = pulsar::published;
    require(p.version != 0 && !(p.version & 1) && p.value[0] == r.c.value[0] && p.value[1] == r.c.value[1]);
    const u32 v = p.version;
    r.steps(5);
    require(p.version == v);                     // stopped, nothing changed
    r.press(MUTE_SD); r.release(MUTE_SD);
    require(p.version != v && p.mutes == 1u << 1 && !(p.version & 1));
    set_shift(r.c, 1); r.press(MUTE_BD); r.release(MUTE_BD); set_shift(r.c, 0);
    require(p.alt == 1u << 0 && p.mutes == 1u << 1);   // second voices publish too
    r.set(Accent, 1); r.steps(1);
    require(p.value[3] == r.c.value[3]);
    r.press(START); r.release(START);
    r.steps(1);
    const u32 running = p.version;
    r.steps(60);
    require(p.version != running);               // running: every step
}

// render() replays what the track heard: the same hits, ticks and velocities as
// a live START held for eight bars with the same settings, mutes and densities.
void render_matches_live() {
    Rig r;
    r.set(Rhythm, G("HOUSE")); r.set(Var, kAuto); r.set(Gen, 3); r.set(Accent, 4); r.set(Fill, 1);
    r.s.mutes = 1u << 2;
    r.s.alt = 1u << 0 | 1u << 4;   // second kick and short hat: render must pick the same pads
    r.s.dens[4] = 2;
    r.s.dens_all = -1;
    r.press(START); r.release(START);
    r.steps(960 * 8);
    std::vector<Sound> ons;
    for (const Sound& x : r.sounds) if (x.on) ons.push_back(x);
    require(r.count(BD2, 0, 960 * 8) > 0 && r.count(BD, 0, 960 * 8) == 0 && r.count(CH, 0, 960 * 8) == 0);
    static pulsar::Rendered hits[2048];
    const u32 n = pulsar::render(pulsar::published, 960 * 8, hits, 2048);
    u32 first = 0;
    while (first < n && first < ons.size() && hits[first].tick == ons[first].at && hits[first].pitch == ons[first].pitch && hits[first].velocity == ons[first].velocity) ++first;
    if (n != ons.size() || first < n) {
        std::fprintf(stderr, "render %u live %u, first difference %u\n", n, static_cast<unsigned>(ons.size()), first);
        for (u32 i = first > 4 ? first - 4 : 0; i < first + 8 && i < n && i < ons.size(); ++i)
            std::fprintf(stderr, "%u: render %u %u %u | live %u %u %u\n", i, hits[i].tick, hits[i].pitch, hits[i].velocity, ons[i].at, ons[i].pitch, ons[i].velocity);
    }
    require(n == ons.size() && n > 60 && first == n);
    const pulsar::Grid g = pulsar::grid(pulsar::published);
    require(g.step == 60 && g.bar == 960);
    // A small buffer keeps the earliest hits and still counts the whole part.
    require(pulsar::render(pulsar::published, 960 * 8, hits, 10) == n && hits[9].tick == ons[9].at);
    // The grid follows RATE and the metre: SHUFFLE at 1/2 is 12 steps of 160.
    pulsar::Published p = pulsar::published;
    p.value[Rhythm] = word(G("SHUFFLE"), kChoices[Rhythm]);
    p.value[Rate] = word(0, kChoices[Rate]);
    require(pulsar::grid(p).step == 160 && pulsar::grid(p).bar == 1920);
    // An empty first step (REGGAE) renders without the dummy tone.
    p = pulsar::published;
    p.value[Rhythm] = word(G("REGGAE"), kChoices[Rhythm]);
    const u32 m = pulsar::render(p, 960, hits, 2048);
    for (u32 i = 0; i < m; ++i) require(hits[i].pitch >= 53 && hits[i].pitch <= 76);
}

void arrangement() {
    Rig r;
    r.set(Rhythm, G("HOUSE"));  // HOUSE
    r.set(Var, kAuto);      // auto
    require(r.value(0) == "hous" && r.value(1) == "auto");
    r.press(START); r.release(START);
    const D::Genre& g = D::genres[G("HOUSE")];
    require(r.s.cur.role == D::kRoleIntro && r.s.cur.len % D::patterns[g.first_var + r.s.cur.vi].bars == 0);
    u32 crashes = 0, roles = 0;
    u8 last_role = r.s.cur.role;
    for (u32 bar = 0; bar < 96; ++bar) {
        require(r.s.vi < g.vars && r.s.pattern < D::kPatterns);
        if (r.s.crash) ++crashes;
        if (r.s.cur.role != last_role) { ++roles; last_role = r.s.cur.role; }
        r.steps(960);
    }
    require(roles >= 6 && crashes >= 2 && r.s.flow_loop);
    require(r.s.running);
    // VARY: full GENERATE while the key is held, GEN off otherwise.
    Rig vary;
    vary.set(Rhythm, G("HOUSE"));
    vary.press(START); vary.release(START);
    vary.press(VARY);
    require(vary.lit() >> bVARY & 1);
    Rig plain;   // the same rhythm without VARY: the bar differs while the key is held
    plain.set(Rhythm, G("HOUSE"));
    plain.press(START); plain.release(START);
    vary.steps(960); plain.steps(960);
    bool differs = vary.sounds.size() != plain.sounds.size();
    for (size_t i = 0; !differs && i < vary.sounds.size(); ++i)
        differs = vary.sounds[i].pitch != plain.sounds[i].pitch || vary.sounds[i].at != plain.sounds[i].at;
    require(differs);
    vary.release(VARY);
    require(!(vary.lit() >> bVARY & 1));
    // BUILD: two bars, then a crash.
    Rig build;
    build.set(Rhythm, G("HOUSE"));
    build.press(START); build.release(START);
    build.press(BUILD); build.release(BUILD);
    require(build.lit() >> bBUILD & 1);
    build.steps(960);
    require(build.s.build_bars == 1 && build.text().find("BUILD") != std::string::npos);
    build.steps(960);
    require(build.s.build_bars == 0 && build.s.after_build);
    build.steps(960);
    require(build.s.crash);
}

// A recorded sequence of keys plays back as it was played: the same presses at
// the same steps give the same hits, whatever happened before START.
void determinism() {
    auto perform = [](Rig& r, u32 lead) {
        r.set(Rhythm, G("HOUSE")); r.set(Var, kAuto); r.set(Gen, 4);   // HOUSE, auto, GENERATE 100
        r.steps(lead);
        r.press(START); r.release(START);
        r.steps(100); r.press(FILL); r.release(FILL);
        r.steps(200); r.press(ROLL);
        r.steps(200); r.release(ROLL);
        r.steps(460); r.press(VARY); r.release(VARY);
        r.steps(960); r.press(MUTE_CH); r.release(MUTE_CH);
        r.steps(960); r.press(BUILD); r.release(BUILD);
        r.steps(960 * 6);
        r.press(BREAK); r.steps(480); r.release(BREAK);
        r.steps(960 * 4);
    };
    Rig a, b, c;
    perform(a, 0);
    perform(b, 0);
    perform(c, 37);
    require(a.sounds.size() > 400 && a.sounds.size() == b.sounds.size() && a.sounds.size() == c.sounds.size());
    for (u32 i = 0; i < a.sounds.size(); ++i) {
        require(a.sounds[i].at == b.sounds[i].at && a.sounds[i].pitch == b.sounds[i].pitch && a.sounds[i].velocity == b.sounds[i].velocity && a.sounds[i].on == b.sounds[i].on);
        require(a.sounds[i].at + 37 == c.sounds[i].at && a.sounds[i].pitch == c.sounds[i].pitch && a.sounds[i].velocity == c.sounds[i].velocity);
    }
    require(a.s.bar == c.s.bar && a.s.vi == c.s.vi && a.s.cur.role == c.s.cur.role);
    // A START note on step 1 of every bar, as a looping pattern plays it: one
    // kick per downbeat, the phrase goes on, whether the note lands just before
    // or just after the bar line.
    Rig loop;
    loop.set(Rhythm, G("HOUSE")); loop.set(Var, 2);   // HOUSE, GROOVE A: four kicks a bar
    loop.press(START); loop.release(START);
    for (u32 bar = 1; bar <= 8; ++bar) {
        const u32 target = 960 * bar - (bar & 1);   // odd bars: the note one step early
        loop.steps(target - loop.at);
        loop.press(START); loop.release(START);
        loop.steps(2);
        require(loop.s.bar == bar);
        if (loop.count(BD, 960 * bar - 1, 960 * bar + 1) != 1) {
            std::fprintf(stderr, "bar %u: at %u step %u tick %u BD:", bar, loop.at, loop.s.step, loop.s.tick);
            for (u32 x : loop.ons(BD, 960 * bar - 70)) std::fprintf(stderr, " %u", x);
            std::fprintf(stderr, "\n");
        }
        require(loop.count(BD, 960 * bar - 1, 960 * bar + 1) == 1);   // one kick, within a step of the bar line
    }
    require(loop.live() == 1 && loop.s.bar == 8);
    // HOLD off: a note's length is the time it plays, and it stops with the note-off.
    Rig note;
    note.set(Rhythm, G("HOUSE")); note.set(Var, 2); note.set(Hold, 0);
    note.press(START);
    note.steps(1920);
    note.release(START);
    note.steps(960);
    require(note.count(BD, 0, 1920) == 8 && note.count(BD, 1920, 2880) == 0 && note.live() == 0);
}

void pending_rhythm() {
    Rig r;
    r.press(START); r.release(START);
    r.steps(100);
    r.set(Rhythm, G("DISCO 1"));  // DISCO 1 from the next bar
    r.steps(2);
    require(r.s.pending_genre == G("DISCO 1") && r.text().find(">DISCO 1") != std::string::npos);
    r.steps(960);
    require(r.s.genre == G("DISCO 1") && r.s.pending_genre == pulsar::kNone && r.s.step <= 1);
    require(r.text().find("DISCO 1 A 002.1") == 0);
}

void crash_key_and_passthrough() {
    Rig r;
    Plan plan;
    require(pulsar::press(r.s, r.c, CRASH, 90, plan) && plan.count == 1 && plan.tones[0].pitch == CR && plan.tones[0].velocity == 90);
    require(pulsar::release(r.s, CRASH) == false);
    require(!pulsar::press(r.s, r.c, 40, 90, plan));   // below the keyboard: the instrument's
    require(!pulsar::press(r.s, r.c, 80, 90, plan));   // above it
}

// Shift + a MUTE key switches the group to its second voice in the kit and
// leaves the mute alone; the choice survives stop and reset and reaches render().
void shift_second_voices() {
    Rig r;
    r.set(Rhythm, G("DISCO 1"));   // DISCO 1: kicks, snare, hats
    r.set(Fill, 0);     // no automatic fill: every bar repeats
    r.press(START); r.release(START);
    r.steps(960);
    const u32 kicks = r.count(BD, 0, 960), snares = r.count(SD, 0, 960);
    require(kicks > 0 && snares > 0 && r.count(BD2, 0, 960) == 0);
    set_shift(r.c, 1);
    r.press(MUTE_BD); r.release(MUTE_BD);
    set_shift(r.c, 0);
    require(r.s.alt == 1u << 0 && r.s.mutes == 0);
    require(r.first() == 0xfffu && !r.says(" M:"));        // KICK not muted: light without Shift
    set_shift(r.c, 1);
    // Shift held: the shades still show on/off, kick's second voice is its ring (dot 26), PLAY lamps dark.
    require(r.lit() == (0xfffu << bMUTE0 | 1u << 26 | kRetroLamp) && r.text() == "2ND BD");
    set_shift(r.c, 0);
    r.steps(960);
    require(r.count(BD, 960, 1920) == 0 && r.count(BD2, 960, 1920) == kicks);
    require(r.count(SD, 960, 1920) == snares);              // the other groups play as before
    // A long Shift hold is no momentary toggle: the press switches, the release does nothing.
    set_shift(r.c, 1);
    r.press(MUTE_BD);
    r.steps(200);
    require(r.s.alt == 0);
    r.release(MUTE_BD);
    set_shift(r.c, 0);
    require(r.s.alt == 0 && r.s.mutes == 0);
    // SNARE, HAT and CYM: the pattern, the CRASH key and the crash after BREAK follow.
    set_shift(r.c, 1);
    r.press(MUTE_SD); r.release(MUTE_SD);
    r.press(MUTE_CH); r.release(MUTE_CH);
    r.press(MUTE_CY); r.release(MUTE_CY);
    require(r.text() == "2ND SD HH CY");
    {   // the other groups' rings are PLAY lamps slid seven keys right (pulsar-019)
        pulsar::Page d = {}; pulsar::compose(r.s, r.c, d);
        require((d.lit & 0xfffu) == (1u << 1 | 1u << 4 | 1u << 6) && !(d.lit >> 26 & 1));
        require(d.dx[1] == 224 && d.dx[4] == 224 && d.dx[6] == 224 && d.dx[2] == 0);
    }
    set_shift(r.c, 0);
    const u32 from = r.at;
    r.steps(960);
    require(r.count(SD, from, from + 960) == 0 && r.count(SD2, from, from + 960) == snares);
    require(r.count(CH, from, from + 960) == 0 && r.count(CH2, from, from + 960) > 0);
    Plan plan;
    require(pulsar::press(r.s, r.c, CRASH, 90, plan) && plan.count == 1 && plan.tones[0].pitch == RIDE);
    pulsar::release(r.s, CRASH);
    r.press(BREAK); r.steps(10); r.release(BREAK);
    const u32 released = r.at;
    r.steps(240);
    require(r.count(RIDE, released, released + 240) >= 1);
    // A mute without Shift still mutes the switched group; both marks are read by Shift.
    r.press(MUTE_SD); r.release(MUTE_SD);
    require(r.s.mutes == 1u << 1 && r.s.alt == (1u << 1 | 1u << 4 | 1u << 6));
    require(r.first() == (0xfffu & ~(1u << 1)) && !r.says(" M:"));   // without Shift the shades are the mutes
    set_shift(r.c, 1);
    require(r.lit() == ((0xfffu & ~(1u << 1)) << bMUTE0 | 1u << 1 | 1u << 4 | 1u << 6 | kRetroLamp));   // Shift: mutes as shades, voices as rings
    set_shift(r.c, 0);
    // Stop and reset keep the choice, like a mute.
    r.press(STOP); r.release(STOP);
    pulsar::reset(r.s);
    require(r.s.alt == (1u << 1 | 1u << 4 | 1u << 6) && r.s.mutes == 1u << 1);
    // Shift on a PLAY key changes nothing: START still starts.
    set_shift(r.c, 1);
    r.press(START); r.release(START);
    set_shift(r.c, 0);
    require(r.s.running);
    // The line never overflows with every group switched.
    r.s.alt = 0xfff;
    set_shift(r.c, 1);
    require(r.fits() && r.text().substr(0, 6) == "2ND BD");
    set_shift(r.c, 0);
}

void screen() {
    Rig r;
    for (u32 slot = 0; slot < 8; ++slot)
        for (u32 choice = 0; choice < kChoices[slot]; ++choice) {
            r.set(slot, choice);
            for (u32 i = 0; i < 8; ++i) require(r.value(i).size() >= 1 && r.value(i).size() <= 4);
            require(r.fits());
        }
    Rig p;
    require(p.value(4) == "off" && p.value(5) == "x1" && p.value(6) == "+0" && p.value(7) == "on");
    require(p.value(0) == "RK1" && p.value(1) == "A" && p.value(2) == "4" && p.value(3) == "75");
    p.set(Rhythm, G("HOUSE")); p.set(Var, 2);
    // Modern VAR: the number and the variation's role (m main, i intro, p peak, b break, u build).
    const D::Genre& house = D::genres[G("HOUSE")];
    require(p.value(0) == "hous" && p.value(1) == std::string("3") + "mipbu"[D::patterns[house.first_var + 2].kind]);
    require(p.lit() == (0xfffu << bMUTE0 | kModernLamp));  // stopped, nothing held: PLAY lamps dark, every group on its first voice
    p.press(START);
    require(p.play() == 1u << bSTART);        // step 1: START flashes with the beat
    p.release(START);
    require(p.play() == 1u << bSTART);        // latched: still running
    p.steps(70);                              // step 2: the bar's first beat flashes two steps
    require(p.play() == 1u << bSTART);
    p.steps(60);                              // step 3: between beats START is dark
    p.press(MUTE_SD); p.release(MUTE_SD);     // a tap mutes
    require(p.play() == 0u && !p.says(" M:") && p.first() == (0xfffu & ~(1u << 1)));
    p.steps(130);                             // tick 260: step 5, the next beat
    require(p.play() == 1u << bSTART && p.first() == (0xfffu & ~(1u << 1)));
    p.press(STOP);
    require(p.pool() == kModernLamp);         // STOP held: its lamp is a pool lamp now (HOUSE: MODERN)
    p.set(Rhythm, 0);
    require(p.pool() == kRetroLamp);          // the encoder in RETRO: the other band
    set_shift(p.c, 1);
    require(p.pool() == kRetroLamp);          // Shift keeps the pool lamp
    set_shift(p.c, 0);
    p.set(Rhythm, G("HOUSE"));
    p.release(STOP);
    require(p.play() == 0u && p.first() == (0xfffu & ~(1u << 1)));   // stopped; SNARE still muted
    p.press(BREAK);
    require(p.lit() >> bBREAK & 1);
    p.release(BREAK);
    require(!(p.lit() >> bBREAK & 1));
    // Every group muted: the line names none of them and keeps its metre.
    p.s.mutes = 0xfff;
    require(p.fits() && !p.says(" M:") && p.right().find('/') != std::string::npos);
    p.press(START); p.release(START);
    require(p.fits() && !p.says(" M:") && p.right().find('/') != std::string::npos);
}

// Every rhythm with every VAR choice: bars with fills play valid patterns, the
// header holds four characters and the line fits; retro VAR names its letters
// and sequences, and the stopped line names the pool.
void pools_and_variations() {
    for (u32 genre = 0; genre < D::kGenres; ++genre) {
        const D::Genre& g = D::genres[genre];
        for (u32 v = 0; v < kChoices[Var]; ++v) {
            Rig r;
            r.set(Rhythm, genre); r.set(Var, v); r.set(Fill, 1); r.set(Gen, 2);
            require(r.value(0) == g.code && r.value(1).size() >= 1 && r.value(1).size() <= 4);
            const std::string stopped = r.text();
            require(r.fits() && stopped.find(genre < D::kRetroGenres ? "RETRO " : "MODERN ") == 0);
            const std::string m = std::string(" ") + D::metres[g.metre].name;
            require(stopped.size() >= m.size() && stopped.compare(stopped.size() - m.size(), m.size(), m) == 0);
            if (g.mode == D::kRetro && v < g.vars) require(r.value(1) == std::string(1, "ABCDEFGH"[v]));
            r.press(START); r.release(START);
            for (u32 bar = 0; bar < 6; ++bar) {
                require(r.s.vi < g.vars && r.s.pattern < D::kPatterns && r.fits());
                r.steps(D::metres[g.metre].tps * g.spb);
            }
        }
        // Codes: retro in capitals, modern in small letters.
        for (const char* c = g.code; *c; ++c)
            require(g.mode == D::kRetro ? !(*c >= 'a' && *c <= 'z') : !(*c >= 'A' && *c <= 'Z'));
    }
    // Retro sequences: VAR 7 on a rhythm with A..F plays A B A B.
    Rig r;
    r.set(Rhythm, G("ROCK 1")); r.set(Var, 6);
    require(D::genres[G("ROCK 1")].vars == 6 && r.value(1) == "AB");
    r.press(START); r.release(START);
    u8 seen[4];
    for (u32 bar = 0; bar < 4; ++bar) { seen[bar] = r.s.vi; r.steps(960); }
    require(seen[0] == 0 && seen[1] == 1 && seen[2] == 0 && seen[3] == 1);
    // A rhythm from the other pool waits for the next bar and says so.
    Rig x;
    x.set(Rhythm, G("HOUSE"));
    x.press(START); x.release(START);
    x.steps(100);
    x.set(Rhythm, G("REGGAE"));
    x.steps(2);
    require(x.says(">REGGAE") && !x.says("RETRO") && x.fits());
    // The dial's needle: over the first tick for the first rhythm of a pool, the last tick
    // (336 px right) for the last, on the pool's own dot.
    {
        Rig n;
        pulsar::Page d = {};
        n.set(Rhythm, 0); d = {}; pulsar::compose(n.s, n.c, d);
        require(d.dx[bNEEDLE_RETRO] == 0 && (d.lit & kPool) == kRetroLamp);
        n.set(Rhythm, D::kRetroGenres - 1); d = {}; pulsar::compose(n.s, n.c, d);
        require(d.dx[bNEEDLE_RETRO] == 336);
        n.set(Rhythm, D::kRetroGenres); d = {}; pulsar::compose(n.s, n.c, d);
        require(d.dx[bNEEDLE_MODERN] == 0 && (d.lit & kPool) == kModernLamp);
        n.set(Rhythm, D::kGenres - 1); d = {}; pulsar::compose(n.s, n.c, d);
        require(d.dx[bNEEDLE_MODERN] == 336);
    }
    // A long name with muted groups: the line names no mutes and keeps the metre.
    {
        Rig m;
        m.set(Rhythm, G("DEEP HOUSE")); m.set(Var, 2);
        m.press(START); m.release(START);
        m.press(MUTE_BD); m.release(MUTE_BD); m.press(MUTE_SD); m.release(MUTE_SD);
        require(m.s.mutes == 3u && !m.says(" M:") && m.right().find('/') != std::string::npos && m.fits());
    }
    // Retro BUILD ends with a crash on the next downbeat, as the README says.
    {
        Rig b;
        b.set(Rhythm, G("ROCK 1"));
        b.press(START); b.release(START);
        b.steps(100);
        b.press(BUILD); b.release(BUILD);
        bool crashed = false;
        for (u32 i = 0; i < 4 && !crashed; ++i) { b.steps(960); crashed = b.s.crash != 0; }
        require(crashed);
    }
    // Every retro rhythm's BUILD finds its roll: TRIPLET on a triplet grid, else ROLL
    for (u32 genre = 0; genre < D::kRetroGenres; ++genre) {
        const D::Genre& g = D::genres[genre];
        // (rhythms whose family list leaves the roll out end the build with one of their own fills)
        require(pulsar::fill_named(g, D::metres[g.metre].len[0] == 3 ? "TRIPLET" : "ROLL") != nullptr || g.fills >= 2);
    }
    // The metre in the running line: a waltz in 3/4, a shuffle in 12/8.
    Rig w;
    w.set(Rhythm, G("JAZZ WALTZ"));
    w.press(START); w.release(START);
    require(w.says(" 3/4"));
    Rig sh;
    sh.set(Rhythm, G("SHUFFLE"));
    sh.press(START); sh.release(START);
    require(sh.says(" 12/8"));
}
// Metres beyond 4/4: beats from the data's groups (7/8 = 4+4+6), FILL from the beat line
// nearest the middle; fill-in START; BUILD stretched to four bars; GEN hum; flams.
void metres_and_entries() {
    // Every rhythm: the counter walks its beats and START flashes once per beat, twice on the one.
    for (u32 genre = 0; genre < D::kGenres; ++genre) {
        const D::Genre& g = D::genres[genre];
        const D::Metre& m = D::metres[g.metre];
        Rig r;
        r.set(Rhythm, genre); r.set(Fill, 0);
        r.press(START); r.release(START);
        u32 flashes = 0, beats = 0;
        bool was = false;
        for (u32 t = 0; t < static_cast<u32>(m.tps) * g.spb; ++t) {
            const bool lit = r.play() >> bSTART & 1;
            if (lit && !was) ++flashes;
            was = lit;
            const std::string line = r.text();
            const size_t dot = line.find('.');
            if (dot != std::string::npos && dot + 1 < line.size()) { const u32 b = static_cast<u32>(line[dot + 1] - '0'); if (b > beats) beats = b; }
            r.step();
        }
        require(flashes == m.groups && beats == m.groups);
        const u32 half = pulsar::half_step(g);
        u32 start = 0;
        bool on_line = false;
        for (u32 i = 0; i < m.groups; ++i) { on_line = on_line || start == half; start += m.len[i]; }
        require(on_line && half > 0 && half < g.spb);
    }
    {   // 7/8 in sixteenths: 2+2+3, the fill takes over on step 9 (the 3).
        const D::Genre g = {"", "", D::kRetro, 14, 3, 0, 120, 0, 0, 0, 0, "", 6};
        require(std::strcmp(D::metres[6].name, "7/8") == 0 && pulsar::half_step(g) == 8);
        require(pulsar::beat_of(g, 9).index == 2 && pulsar::beat_of(g, 9).pos == 1 && pulsar::beat_of(g, 13).len == 6);
    }
    // FILL while stopped arms a fill-in: lit on the key, START plays a fill bar, then the
    // rhythm with a crash on its one. A second tap disarms.
    for (const char* name : {"ROCK 1", "HOUSE"}) {
        Rig r;
        r.set(Rhythm, G(name)); r.set(Fill, 0);
        r.press(FILL); r.release(FILL);
        require(r.s.fill_armed && (r.play() >> bFILL & 1));
        r.press(FILL); r.release(FILL);
        require(!r.s.fill_armed && !(r.play() >> bFILL & 1));
        r.press(FILL); r.release(FILL);
        r.press(START); r.release(START);
        require(r.s.fill_active && !r.s.fill_armed && (r.play() >> bFILL & 1));
        r.steps(960);
        require(!r.s.fill_active && r.s.crash && r.s.vi == 0 && r.s.bar_in_var == 1);
    }
    // BUILD: a second tap in its first bar makes four bars before the crash.
    {
        Rig b;
        b.set(Rhythm, G("ROCK 1")); b.set(Fill, 0);
        b.press(START); b.release(START);
        b.steps(100);
        b.press(BUILD); b.release(BUILD);
        b.steps(900);                          // bar 2: the build's first bar
        b.press(BUILD); b.release(BUILD);
        require(b.s.build_total == 4);
        u32 bars = 0;
        while (!b.s.crash && bars < 8) { b.steps(960); ++bars; }
        require(bars == 4);
    }
    // GEN hum: the same notes as GEN off, some later; page 2 says "hum".
    {
        Rig off, hum;
        hum.set(Gen, 1);
        require(hum.value(4) == "hum");
        for (Rig* r : {&off, &hum}) { r->set(Rhythm, G("FUNK")); r->set(Fill, 0); r->press(START); r->release(START); r->steps(1920); }
        u32 pitches_off[128] = {}, pitches_hum[128] = {}, off_grid_off = 0, off_grid_hum = 0;
        for (const Sound& x : off.sounds) if (x.on) { ++pitches_off[x.pitch]; if (x.at % 60) ++off_grid_off; }
        for (const Sound& x : hum.sounds) if (x.on) { ++pitches_hum[x.pitch]; if (x.at % 60) ++off_grid_hum; }
        for (u32 n = 0; n < 128; ++n) require(pitches_off[n] == pitches_hum[n]);   // no new or lost notes
        require(off_grid_off == 0 && off_grid_hum > 0);                              // some land late
    }
    // A flam: a soft grace note, then the hit a few ticks later on the same pad.
    bool found = false;
    for (u32 genre = 0; genre < D::kRetroGenres && !found; ++genre)
    for (u32 vi = 0; vi < D::genres[genre].vars && !found; ++vi) {
        const D::Genre& g = D::genres[genre];
        const D::Pattern& a = D::patterns[g.first_var + vi];
        if (a.bars != 1) continue;
        for (u32 l = 0; l < a.lanes && !found; ++l) {
            const D::Lane& lane = D::lanes[a.first_lane + l];
            for (u32 st = 0; st < g.spb && !found; ++st) {
                if (D::steps[lane.offset + st] != 'f') continue;
                found = true;
                Rig r;
                r.set(Rhythm, genre); r.set(Var, vi); r.set(Fill, 0);
                r.press(START); r.release(START);
                r.steps(D::metres[g.metre].tps * g.spb);
                const u32 pad = D::voices[lane.voice].pad, at = st * D::metres[g.metre].tps;
                const Sound* grace = nullptr;
                const Sound* hit = nullptr;
                for (const Sound& x : r.sounds) {
                    if (!x.on || x.pitch != pad || x.at + 1 < at || x.at > at + 10) continue;
                    if (!grace) grace = &x; else if (!hit) hit = &x;
                }
                require(grace && hit && hit->at > grace->at && hit->at - grace->at <= 10 && grace->velocity < hit->velocity);
            }
        }
    }
    require(found);
    // locate's reciprocal: phase / step exact for every step length of every metre and RATE.
    for (u32 m = 0; m < D::kMetres; ++m)
        for (u32 st : {D::metres[m].tps * 2u, static_cast<u32>(D::metres[m].tps), D::metres[m].tps / 2u}) {
            const u32 mul = (1u << 20) / st + 1;
            if (st > pulsar::kFastStep) continue;   // longer steps take the division
            for (u32 phase = 0; phase < pulsar::kFastPhase; ++phase) require(((phase * mul) >> 20) == phase / st);
        }
    // ACCENT is the depth of the dynamics: at 0 every hit plays at 100, at 100 they spread wide.
    {
        u32 lo[2] = {127, 127}, hi[2] = {0, 0};
        for (u32 k = 0; k < 2; ++k) {
            Rig a;
            a.set(Rhythm, G("FUNK")); a.set(Fill, 0); a.set(Accent, k ? 4 : 0);
            a.press(START); a.release(START);
            a.steps(1920);
            for (const Sound& x : a.sounds) if (x.on) { if (x.velocity < lo[k]) lo[k] = x.velocity; if (x.velocity > hi[k]) hi[k] = x.velocity; }
        }
        require(lo[0] == 100 && hi[0] == 100);
        require(hi[1] == 127 && lo[1] <= 40);
    }
    // STOP and CRASH light their own lamps again (the needles moved to dots 24/25): STOP
    // while held, a CRASH tap for an eighth note; the needle stays on its band.
    {
        Rig k;
        k.set(Rhythm, G("HOUSE"));
        k.press(START); k.release(START);
        k.press(CRASH); k.release(CRASH);
        require((k.play() >> bCRASH & 1) && k.pool() == kModernLamp);
        k.steps(130);
        require(!(k.play() >> bCRASH & 1));
        k.press(STOP);
        require((k.play() >> bSTOP & 1) && k.pool() == kModernLamp);
        k.release(STOP);
        require(!(k.play() >> bSTOP & 1));
    }
}
}  // namespace

int main() {
    data_integrity();
    clock_and_drains();
    hold_and_stop();
    dummy_tone();
    fills_and_ending();
    mutes_and_holds();
    rolls_straight_rate();
    stutter();
    rate_alignment();
    arrangement();
    determinism();
    pending_rhythm();
    crash_key_and_passthrough();
    shift_second_voices();
    screen();
    publication();
    render_matches_live();
    pools_and_variations();
    metres_and_entries();
    std::printf("pulsar engine: 19 checks OK (State %u B)\n", static_cast<unsigned>(sizeof(pulsar::State)));
    return 0;
}
