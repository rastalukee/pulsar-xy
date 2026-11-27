// SPDX-License-Identifier: MIT
// Pulsar: a rhythm composer as an OP-XY note player for a drum track.
//
// The player owns the track's 24 keys as a performance panel and drives the kit
// itself: it counts the stock player steps (240 per quarter note at the project
// tempo) that the SDK announces through update(), and on every grid step issues
// a Replace on the latched START record with the pads that hit now. Nothing
// here allocates, blocks or touches the GUI; State is zeroed by stock.
//
// Lower octave (key = note - lowest_key, F at 0). White keys are taps, black keys
// act while held, so the keyboard itself tells the gesture:
//    0 F   START   latch the rhythm from step 1; again: restart the bar (sync)
//    1 F#  BREAK   held: no kick, snare, clap; released: crash on the next beat
//    2 G   STOP    stop at once
//    3 G#  DROP    held: kick only
//    4 A   FILL    a fill from the beat line nearest mid-bar; stopped: arm a fill-in for START
//    5 A#  ROLL    held: hats in 32nds, snare hits roll
//    6 B   BUILD   two bars of build-up (a second tap in the first: four), then crash
//    7 C   CORE    toggle: only kick, snare and closed hat play
//    8 C#  STUT    held: the current beat repeats
//    9 D   CRASH   one crash, right now
//   10 D#  VARY    held: the beat mutates at full GENERATE
//   11 E   END     a fill, then a final kick + crash and stop
// Upper octave: mute groups bd sd cp rm hh oh cy tm cg bl sh pc. A press toggles the
// group at once (a recorded note mutes on its step); a key held longer than an eighth
// note is momentary; a key held while DENS turns edits that group's density instead.
// Shift + a mute key toggles the group's second voice in the stock kit (kAlt below)
// and never touches the mute. Sequenced notes carry no Shift, so choose second voices
// before recording. The page draws the 24 keys as round buttons: a lower key lights
// while held or while its function runs; an upper key is light on the first voice,
// dark on the second. Muted groups are named at the end of the line.
//
// Page 1: RHYTHM (retro rhythms, then modern genres, on the Dial's two bands),
//         VAR (1..12, auto; retro: A..H then sequences), FILL every n bars, ACCENT.
// Page 2: GEN (off, hum = humanize only, then mutation 15..100), RATE, DENS, HOLD.
// Metres come with the data (patterns.hpp, Metre): a bar is `steps` steps of `tps`
// player ticks, grouped into beats (4/4, 3/4, 12/8, 5/4, 6/8, 7/8 = 2+2+3, 9/8 =
// 2+2+2+3); the counter, the START lamp (two steps on the one), dynamics, STUT and
// the mid-bar FILL follow the groups. Pulsar plays straight: the stock step clock
// walks the project's groove map (docs/abi-1.2.1.md), so the OP-XY's own swing is
// expected to move its hits; kGenreSwing re-enables each genre's built-in swing
// should that prove wrong on the device. Without HOLD the rhythm plays while START
// is held; with HOLD its record stays after the release and STOP, END or HOLD off end it.
// The clock is `pos`, player ticks since START: bar, step and tick are read from
// it every tick, and bars begin on multiples of the bar's length at the current
// RATE, so a RATE change mid-bar keeps Pulsar's bar lines on the project's.
// The player also publishes its settings (snapshot.hpp) for the pulsarsnap
// extension, which renders the part into the pattern with render() below.
#include <opxy/player.hpp>
#include <opxy/divide.hpp>
#include "patterns.hpp"
#include "snapshot.hpp"

namespace pulsar {
using opxy::u8;
using opxy::u16;
using opxy::u32;
using opxy::i32;
using opxy::player::Controls;
using opxy::player::Plan;
using opxy::player::Tone;
using opxy::player::Update;
using opxy::player::max_tones;
namespace D = data;

const u32 kQuarterTicks = 240;   // stock player steps per quarter note
const u32 kMaxHits = 32;
const u32 kHoldTicks = 120;      // a mute key held this long is momentary
const u32 kKeys = 24;
const u8 kNone = 0xff;
const u16 kNoPattern = 0xffff;
const u8 kDummyPitch = 127;      // no pad: keeps a record alive without sounding
const u16 kDummyDelay = 65535;
const u32 kFlow = 8;
const u32 kFastPhase = 8192;     // locate: phase / step by reciprocal is exact below this (tests/engine.cpp)
const u32 kFastStep = 160;       // ... for step lengths up to this (st 240 errs from phase 4799); longer divide
const u32 kGenreSwing = 0;       // 1: delay odd 16ths by the genre's own swing (fallback if the project's swing does not reach player output)

// Lower row (taps) and upper row (held) of the lower octave, F at 0. CORE on C, END on E
// (pulsar-010; earlier builds had them the other way round).
enum Key { kKeyStart = 0, kKeyBreak = 1, kKeyStop = 2, kKeyDrop = 3, kKeyFill = 4, kKeyRoll = 5, kKeyBuild = 6,
           kKeyCore = 7, kKeyStutter = 8, kKeyCrash = 9, kKeyVary = 10, kKeyEnd = 11, kKeyMute0 = 12 };
enum Slot { kRhythm, kVar, kFill, kAccent, kGen, kRate, kDens, kHold };
const u32 kChoices[8] = {D::kGenres, D::kMaxVars + 1, 5, 5, 6, 3, 255, 2};   // DENS: an endless knob, read as detents
const u32 kVarAuto = D::kMaxVars;   // VAR: 1..12, auto
enum Group { kGroupBD = 0, kGroupSD = 1, kGroupCP = 2, kGroupCH = 4 };
enum VoiceId { kVoiceKick = 0, kVoiceSnare = 1, kVoiceCrash = 9 };

// Second voices (Shift + MUTE key): a group's pads in the stock kit and what
// they become. Pairings follow the classic rhythm machines: a second kick and
// snare, a shorter hat, ride for the crash and the open hat, claves for the
// rim, maracas for the clap, congas for the toms (and back), cabasa for the
// shakers, cowbell and clave swapped, guiro and perc swapped. A pad without a
// row keeps its sound (bongo L shares tom L's pad, metal has no partner).
struct Alt { u8 group, from, to; };
const Alt kAlt[] = {
    {0, 53, 54},                            // KICK: bd -> bd2
    {1, 55, 56},                            // SNARE: sd -> sd2
    {2, 58, 60},                            // CLAP: clap -> maracas
    {3, 57, 64},                            // RIM: rim -> clave
    {4, 61, 62},                            // HAT: closed hat -> short closed hat
    {5, 63, 66},                            // OHAT: open hat -> ride
    {6, 68, 66}, {6, 66, 68},               // CYM: crash <-> ride
    {7, 65, 71}, {7, 67, 72}, {7, 69, 72},  // TOM: toms -> congas
    {8, 71, 65}, {8, 72, 67},               // CONGA: congas -> toms
    {9, 73, 64}, {9, 64, 73},               // BELL: cowbell <-> clave
    {10, 60, 76}, {10, 59, 76},             // SHAKE: shaker, tambourine -> cabasa
    {11, 74, 75}, {11, 75, 74},             // PERC: guiro <-> perc
};
const u32 kAltCount = sizeof kAlt / sizeof kAlt[0];

const u8 kFillEvery[5] = {0, 2, 4, 8, 16};
const u8 kAccentPercent[5] = {0, 25, 50, 75, 100};
// GEN: off, hum (humanize only, no new notes), then mutation with humanize growing along.
const u8 kGenPercent[6] = {0, 0, 15, 30, 60, 100};
const u8 kHuman[6] = {0, 25, 10, 25, 50, 100};
const u8 kSectionLength[5] = {16, 8, 16, 8, 4};   // by Role: main, intro, peak, break, build
const u8 kFlowFirst[kFlow] = {D::kRoleIntro, D::kRoleMain, D::kRoleMain, D::kRolePeak, D::kRoleBreak, D::kRoleBuild, D::kRolePeak, D::kRoleMain};
const u8 kFlowLoop[kFlow] = {D::kRoleMain, D::kRolePeak, D::kRoleMain, D::kRoleBreak, D::kRoleBuild, D::kRolePeak, D::kRolePeak, D::kRoleMain};

struct Hit { u8 offset, pitch, velocity, done; };
struct Section { u8 role, vi, len; };

struct State {
    u32 rng;                   // reseeded every bar from `seed` and the bar: playback repeats a recording
    u32 seed;
    u32 ticks;                 // stock steps seen, running or not
    u32 mute_down[12];         // the tick a mute key went down, + 1 (0: up)
    Plan out;                  // the Replace the next update emits on root
    u8 out_ready;
    u8 release_old;            // an earlier root to silence, + 1
    u8 stop_now;
    u8 running, root, lowest_key, start_held, hold;
    u8 event_drains, drain_pos;
    u8 stopping;               // ticks left until the record is released
    u8 step_ready;             // this step's hits are built
    u32 pos;                   // player ticks since START: the clock
    u32 bar_pos;               // pos where the current bar began (a multiple of the bar's length)
    u32 loc_bar;               // the bar length bar_pos is a multiple of (locate's fast path)
    u32 loc_st, loc_m;         // a step length and its reciprocal, 2^20 / st + 1
    u16 tick;                  // pos within the step (derived)
    u8 step;
    u16 bar, bar_in_var;
    u8 genre, pending_genre, vi, manual_var;
    u16 pattern, offset;       // the bar's pattern and its step offset
    u8 fill_active, crash, crash_beat, prev_fill;
    Section cur, next;         // modern auto arrangement
    u8 arr_valid, flow_at, flow_loop, last_vi, sec_bar;
    u16 mutes;                 // bit per group
    u16 alt;                   // bit per group: its second voice plays (Shift + MUTE key)
    u8 core, fill_queued, end_queued, ending, ending_bar;
    u8 build_bars, build_total, after_build;
    u8 crash_lamp;             // ticks the CRASH lamp still shows a tap
    u8 fill_armed;             // FILL tapped while stopped: START enters with a fill (survives stop)
    u8 fill_in, after_fill_in; // the first bar is that fill / the bar after it crashes in
    u8 break_held, roll_held, drop_held, stutter_held, stutter_from, vary_held;
    u32 keys_down;             // bit per performance key while it is held (display only)
    signed char dens[12];      // per group density, -3..+3, added to dens_all
    signed char dens_all;
    u8 dens_seen, dens_choice; // the DENS control's last detent
    u16 mute_edit;             // mute keys whose hold edited density: their toggle is undone, release does nothing
    Hit hits[kMaxHits];
    u8 hit_count;
    u8 pub_pending;            // a key event: publish on the next update
    i32 pub_value[8];          // the control words published last by this instance
    i32 w_rhythm, w_hold, w_dens;   // control words as decoded last
    u8 want, hits_left;
    i32 w_rate; u16 st, st_bar; u8 st_genre;   // step_ticks cache: valid while st != 0, RATE word and genre unchanged
};

Published published;           // the last active Pulsar's settings (snapshot.hpp)

namespace {
u32 choice(const Controls& c, u32 slot) {  // Q31 0..1 -> 0..count-1, as stock reads its words
    const i32 value = c.value[slot];
    const u32 v = value < 0 ? 0u : static_cast<u32>(value) >> 16;
    const u32 count = kChoices[slot];
    const u32 step = (v * count) >> 15;
    return step < count ? step : count - 1;
}
u32 random(State& s) {
    if (!s.rng) s.rng = 0x9E3779B9u;
    s.rng = s.rng * 1664525u + 1013904223u;
    return s.rng >> 8;
}
// 0..n-1 from the generator's top 16 bits by a multiply: the Blackfin has no divider, and
// a remainder costs a library call per draw (pulsar-016).
u32 below(State& s, u32 n) { return ((random(s) >> 8) * n) >> 16; }
bool chance(State& s, u32 permille) { return below(s, 1000) < permille; }
const D::Genre& genre_of(u32 index) { return D::genres[index < D::kGenres ? index : 0]; }
const D::Genre& playing(const State& s) { return genre_of(s.genre); }
// The metre (patterns.hpp): steps of `tps` ticks at x1, grouped into beats of 2..6 steps
// (7/8 = 4+4+6 sixteenths, 9/8 = 4+4+4+6, 6/8 = 6+6, 12/8 = four triplets).
const D::Metre& metre_of(const D::Genre& g) { return D::metres[g.metre < D::kMetres ? g.metre : 0]; }
u32 step_ticks(State& s, const Controls& c) {
    if (__builtin_expect(c.value[kRate] == s.w_rate && s.genre == s.st_genre && s.st, 1)) return s.st;
    const u32 base = metre_of(playing(s)).tps;
    const u32 rate = choice(c, kRate);
    const u32 st = rate == 0 ? base * 2 : rate == 2 ? base / 2 : base;
    s.w_rate = c.value[kRate];
    s.st_genre = s.genre;
    s.st = static_cast<u16>(st);
    s.st_bar = static_cast<u16>(st * playing(s).spb);
    return st;
}
// The beat a step falls in: its number, the step's place in it, its length and first step.
struct Beat { u32 index, pos, len, start; };
Beat beat_of(const D::Genre& g, u32 step) {
    const D::Metre& m = metre_of(g);
    u32 start = 0;
    for (u32 i = 0; i < m.groups; ++i) {
        const u32 len = m.len[i] ? m.len[i] : 1;
        if (step < start + len || i + 1 == m.groups) { const Beat b = {i, step - start, len, start}; return b; }
        start += len;
    }
    const Beat b = {0, 0, 1, 0};
    return b;
}
// FILL and END take over from the beat line nearest the middle of the bar (the later one on a tie).
u32 half_step(const D::Genre& g) {
    const D::Metre& m = metre_of(g);
    u32 best = 0, start = 0;
    for (u32 i = 0; i < m.groups; ++i) {
        const u32 d = start * 2 > g.spb ? start * 2 - g.spb : g.spb - start * 2;
        const u32 bd = best * 2 > g.spb ? best * 2 - g.spb : g.spb - best * 2;
        if (start && d <= bd) best = start;
        start += m.len[i];
    }
    return best ? best : g.spb / 2;
}

char* put(char* p, const char* s) { while (*s) *p++ = *s++; *p = 0; return p; }
char* put_n(char* p, const char* s, u32 n) { while (*s && n--) *p++ = *s++; *p = 0; return p; }
char* put_num(char* p, u32 n, u32 digits) {
    char buffer[8];
    u32 len = 0;
    do { buffer[len++] = static_cast<char>('0' + n % 10); n /= 10; } while (n && len < 7);
    while (len < digits) buffer[len++] = '0';
    while (len) *p++ = buffer[--len];
    *p = 0;
    return p;
}

// Patterns of a genre.
const D::Pattern& variation(const D::Genre& g, u32 vi) { return D::patterns[g.first_var + (vi < g.vars ? vi : 0)]; }
// Retro VAR: 1..n play one variation (A..F); the choices after them play
// sequences of variations, one bar each, as far as the rhythm has the letters;
// auto plays the phrase A A A B (C C C D with four or more variations).
struct RetroSeq { u8 len; u8 v[8]; const char* name; };
const RetroSeq kRetroSeq[] = {
    {2, {0, 1}, "AB"}, {2, {2, 3}, "CD"}, {2, {4, 5}, "EF"},
    {4, {0, 0, 0, 1}, "AAAB"}, {4, {0, 1, 2, 3}, "ABCD"}, {4, {2, 2, 2, 3}, "CCCD"},
};
const RetroSeq kRetroAuto[2] = {{4, {0, 0, 0, 1}, "auto"}, {8, {0, 0, 0, 1, 2, 2, 2, 3}, "auto"}};
const u32 kRetroSeqCount = sizeof kRetroSeq / sizeof kRetroSeq[0];
const RetroSeq* retro_seq(const D::Genre& g, u32 var_choice) {
    if (var_choice == kVarAuto) return &kRetroAuto[g.vars >= 4 ? 1 : 0];
    if (var_choice < g.vars) return nullptr;
    const RetroSeq* last = &kRetroAuto[0];
    u32 k = var_choice - g.vars;
    for (u32 i = 0; i < kRetroSeqCount; ++i) {
        const RetroSeq& q = kRetroSeq[i];
        bool fits = true;
        for (u32 j = 0; j < q.len; ++j) fits = fits && q.v[j] < g.vars;
        if (!fits) continue;
        last = &q;
        if (k-- == 0) return &q;
    }
    return last;   // past the sequences: the last one
}
u8 retro_variation(const D::Genre& g, u32 var_choice, u32 bar) {
    const RetroSeq* q = retro_seq(g, var_choice);
    return q ? q->v[bar % q->len] : static_cast<u8>(var_choice);
}
const char kVarLetters[] = "ABCDEFGH";   // G, H: two-bar variations

u8 pick_fill(State& s, const D::Genre& g, u8 kind) {
    u8 found[16];
    u32 n = 0;
    for (u32 i = 0; i < g.fills && n < 16; ++i)
        if (D::patterns[g.first_fill + i].kind == kind) found[n++] = static_cast<u8>(i);
    return n ? found[below(s, n)] : kNone;
}
// The first kind with fills, then any fill; kNone without fills.
u16 choose_fill(State& s, const D::Genre& g, u8 first, u8 second) {
    u8 f = pick_fill(s, g, first);
    if (f == kNone && second != kNone) f = pick_fill(s, g, second);
    if (f == kNone && g.fills) f = static_cast<u8>(below(s, g.fills));
    return f == kNone ? kNoPattern : static_cast<u16>(g.first_fill + f);
}
u8 pick_role(State& s, const D::Genre& g, u8 role, u8 avoid) {
    u8 found[16];
    u32 n = 0;
    for (u32 i = 0; i < g.vars && n < 16; ++i)
        if (variation(g, i).kind == role) found[n++] = static_cast<u8>(i);
    if (!n) {
        if (role == D::kRoleBuild) return kNone;
        u8 lowest = 0, highest = 0;
        for (u32 i = 1; i < g.vars; ++i) {
            if (variation(g, i).energy < variation(g, lowest).energy) lowest = static_cast<u8>(i);
            if (variation(g, i).energy > variation(g, highest).energy) highest = static_cast<u8>(i);
        }
        if (role == D::kRoleIntro || role == D::kRoleBreak) return lowest;
        if (role == D::kRolePeak) return highest;
        for (u32 i = 0; i < g.vars && n < 16; ++i) found[n++] = static_cast<u8>(i);
    }
    if (n > 1 && avoid != kNone) {
        u32 m = 0;
        for (u32 i = 0; i < n; ++i) if (found[i] != avoid) found[m++] = found[i];
        n = m;
    }
    return found[below(s, n)];
}
Section next_section(State& s, const D::Genre& g) {
    Section out = {D::kRoleMain, 0, 1};
    for (u32 tries = 0; tries < kFlow; ++tries) {
        const u8 role = (s.flow_loop ? kFlowLoop : kFlowFirst)[s.flow_at];
        if (++s.flow_at >= kFlow) { s.flow_at = 0; s.flow_loop = 1; }
        const u8 vi = pick_role(s, g, role, s.last_vi);
        if (vi == kNone) continue;
        const u32 bars = variation(g, vi).bars;
        u32 len = role == D::kRoleBuild ? 4 : ((kSectionLength[role] + bars / 2) / bars) * bars;
        if (len < bars) len = bars;
        out.role = role;
        out.vi = vi;
        out.len = static_cast<u8>(len);
        s.last_vi = vi;
        return out;
    }
    return out;
}
void arrangement_reset(State& s, const D::Genre& g) {
    s.flow_at = 0;
    s.flow_loop = 0;
    s.last_vi = kNone;
    s.cur = next_section(s, g);
    s.next = next_section(s, g);
    s.sec_bar = 0;
    s.arr_valid = 1;
}
void switch_genre(State& s, u32 index) {
    s.genre = static_cast<u8>(index);
    s.pending_genre = kNone;
    s.arr_valid = 0;
    s.bar_in_var = 0;
    s.prev_fill = kNone;
    s.build_bars = 0;
    s.after_build = 0;
}
const D::Pattern* fill_named(const D::Genre& g, const char* name) {
    for (u32 i = 0; i < g.fills; ++i) {
        const char* n = D::names[D::patterns[g.first_fill + i].name];
        u32 k = 0;
        while (n[k] && n[k] == name[k]) ++k;
        if (!n[k] && !name[k]) return &D::patterns[g.first_fill + i];
    }
    return nullptr;
}

// Every bar draws its chances from the root's seed and the bar's number, so a
// sequence recorded in the piano roll plays back with the same ghosts, rolls,
// fills and sections (README, Nagrywanie).
void seed_bar(State& s) {
    u32 x = s.seed ^ (s.bar * 0x9E3779B9u);
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    s.rng = x ? x : 1u;
}
// The bar's pattern: a variation (by the arrangement, or by VAR) or a fill.
void plan_bar(State& s, const Controls& c) {
    if (s.pending_genre != kNone) switch_genre(s, s.pending_genre);
    seed_bar(s);
    const D::Genre& g = playing(s);
    s.fill_active = 0;
    s.crash = 0;
    bool built = false;   // the bar after BUILD: its crash plays in retro too (README)
    u16 fill = kNoPattern;
    const u32 var_choice = choice(c, kVar);
    const bool automatic = g.mode == D::kModern && var_choice == kVarAuto;
    const u32 every = kFillEvery[choice(c, kFill)];
    if (var_choice != s.manual_var) { s.manual_var = static_cast<u8>(var_choice); s.bar_in_var = 0; }
    if (s.ending) {  // the last bar: one kick and crash, then silence
        s.ending = 0;
        s.ending_bar = 1;
        s.pattern = kNoPattern;
        s.fill_queued = 0;
        return;
    }
    if (s.fill_in) {   // START with FILL armed: the first bar is a fill, the rhythm starts after it
        s.fill_in = 0;
        fill = choose_fill(s, g, D::kFillLong, D::kFillShort);
        if (fill != kNoPattern) {
            s.after_fill_in = 1;
            s.fill_queued = 0;
            s.pattern = fill;
            s.offset = 0;
            s.fill_active = 1;
            s.prev_fill = D::patterns[fill].kind;
            s.vi = 0;
            return;
        }
    }
    if (s.build_bars) {
        if (g.mode == D::kModern) {
            const u8 b = pick_role(s, g, D::kRoleBuild, kNone);
            s.vi = b == kNone ? s.vi : b;
            if (s.build_bars == 1) fill = choose_fill(s, g, D::kFillBuild, D::kFillLong);
        } else {
            s.vi = 1;
            if (s.build_bars == 1) {
                const D::Pattern* roll = fill_named(g, metre_of(g).len[0] == 3 ? "TRIPLET" : "ROLL");   // triplet grid: 12/8, jazz waltz, 5/4 jazz
                fill = roll ? static_cast<u16>(roll - D::patterns) : choose_fill(s, g, D::kFillLong, kNone);
            }
        }
        if (--s.build_bars == 0) s.after_build = 1;
        s.offset = 0;
    } else {
        if (s.after_fill_in) { s.after_fill_in = 0; s.crash = 1; built = true; }
        if (s.after_build) {
            s.after_build = 0;
            s.crash = 1;
            built = true;
            if (automatic) {
                if (!s.arr_valid) arrangement_reset(s, g);
                s.cur.role = D::kRolePeak;
                s.cur.vi = pick_role(s, g, D::kRolePeak, kNone);
                s.cur.len = 16;
                s.sec_bar = 0;
            }
        }
        if (automatic) {
            if (!s.arr_valid) arrangement_reset(s, g);
            if (s.sec_bar >= s.cur.len) {
                s.cur = s.next;
                s.next = next_section(s, g);
                s.sec_bar = 0;
                if (s.cur.role == D::kRoleMain || s.cur.role == D::kRolePeak) s.crash = 1;
            }
            s.vi = s.cur.vi;
            const bool last = s.sec_bar + 1 == s.cur.len;
            if (s.fill_queued) fill = choose_fill(s, g, D::kFillLong, D::kFillShort);
            else if (last && s.cur.len >= 4) {
                if (s.cur.role == D::kRoleBuild) { if (pick_fill(s, g, D::kFillBuild) != kNone) fill = choose_fill(s, g, D::kFillBuild, kNone); }
                else if (s.next.role == D::kRoleBreak) fill = chance(s, 550) ? choose_fill(s, g, D::kFillDrop, D::kFillLong) : choose_fill(s, g, D::kFillLong, kNone);
                else if (s.next.role == D::kRoleBuild) fill = choose_fill(s, g, D::kFillShort, D::kFillLong);
                else fill = chance(s, 600) ? choose_fill(s, g, D::kFillLong, D::kFillShort) : choose_fill(s, g, D::kFillShort, D::kFillLong);
            } else if (every && (s.sec_bar + 1) % every == 0 && s.cur.role != D::kRoleBuild && s.cur.role != D::kRoleIntro) {
                fill = chance(s, 700) ? choose_fill(s, g, D::kFillShort, D::kFillLong) : choose_fill(s, g, D::kFillLong, D::kFillShort);
            }
            s.offset = static_cast<u16>((s.sec_bar % variation(g, s.vi).bars) * g.spb);
            ++s.sec_bar;
        } else {
            if (g.mode == D::kRetro) {
                // 1..n: A..F, then sequences (AB, CD, EF, AAAB, ABCD, CCCD), auto: A A A B C C C D
                s.vi = retro_variation(g, var_choice, s.bar_in_var);
            } else {
                s.vi = static_cast<u8>(var_choice < g.vars ? var_choice : g.vars - 1);
            }
            const u32 bars = variation(g, s.vi).bars;
            s.offset = static_cast<u16>((s.bar_in_var % bars) * g.spb);
            if (s.fill_queued) fill = choose_fill(s, g, D::kFillLong, D::kFillShort);
            else if (every && (s.bar_in_var + 1) % every == 0)
                fill = chance(s, 600) ? choose_fill(s, g, D::kFillShort, D::kFillLong) : choose_fill(s, g, D::kFillLong, D::kFillShort);
            if (g.mode == D::kModern && s.prev_fill != kNone && s.prev_fill != D::kFillShort) s.crash = 1;
            ++s.bar_in_var;
        }
    }
    s.fill_queued = 0;
    if (fill != kNoPattern) {
        s.pattern = fill;
        s.offset = 0;
        s.fill_active = 1;
        s.prev_fill = D::patterns[fill].kind;
    } else {
        s.pattern = static_cast<u16>(g.first_var + s.vi);
        s.prev_fill = kNone;
    }
    if (g.mode == D::kRetro && !built) s.crash = 0;
}

void add_hit(State& s, u32 offset, u8 pitch, u32 velocity) {
    if (s.hit_count >= kMaxHits) return;
    Hit& h = s.hits[s.hit_count++];
    h.offset = static_cast<u8>(offset > 255 ? 255 : offset);
    h.pitch = pitch;
    h.velocity = static_cast<u8>(velocity > 127 ? 127 : velocity < 1 ? 1 : velocity);
    h.done = 0;
}
// GENERATE: the browser version's mutate(), with gm in percent.
// Exact for the ranges used here (checked exhaustively): no library division.
inline u32 div3(u32 x) { return x * 21846u >> 16; }     // x < 32768
inline u32 div10(u32 x) { return x * 6554u >> 16; }     // x < 16384
inline u32 div100(u32 x) { return x * 5243u >> 19; }    // x < 43698
const u16 kDepth[5] = {0, 64, 128, 192, 256};           // kAccentPercent * 256 / 100
const u8 kCrashVel[5] = {100, 107, 114, 120, 127};      // crash and the END hits: 100 flat at ACCENT 0, up to 127 (as dynamics())
const u8 kLate[6] = {1, 2, 1, 2, 4, 7};                 // kHuman * 6 / 100 + 1
char mutate(State& s, u8 mutate_class, char c, u32 step, u32 gm) {
    if (!gm) return c;
    switch (mutate_class) {
    case D::kMutHat:
        if (c == '.' && chance(s, div10(gm * 12))) return 'g';
        if ((c == 'x' || c == 'g') && chance(s, div10(gm * 7))) return 'r';
        break;
    case D::kMutSnare:
        if (c == '.' && (step & 1) && chance(s, gm >> 1)) return 'g';
        break;
    case D::kMutOpen:
        if (c != '.' && chance(s, div10(gm * 8))) return '.';
        break;
    case D::kMutPerc:
        if (c == '.' && chance(s, div100(gm * 35))) return 'g';
        if (c != '.' && chance(s, div10(gm * 7))) return '.';
        break;
    default: break;
    }
    return c;
}
u32 muted(const State& s) { return s.mutes & 0xfff; }
// The pad a voice plays: its own, or its second voice while the group is switched.
u8 voice_pad(const State& s, const D::Voice& v) {
    if (!(s.alt >> v.group & 1)) return v.pad;
    for (u32 i = 0; i < kAltCount; ++i)
        if (kAlt[i].group == v.group && kAlt[i].from == v.pad) return kAlt[i].to;
    return v.pad;
}
bool silenced(const State& s, u8 group) {
    if (muted(s) >> group & 1) return true;
    if (s.core && group != kGroupBD && group != kGroupSD && group != kGroupCH) return true;
    if (s.break_held && (group == kGroupBD || group == kGroupSD || group == kGroupCP)) return true;
    if (s.drop_held && group != kGroupBD) return true;
    return false;
}
i32 clamp3(i32 v) { return v < -3 ? -3 : v > 3 ? 3 : v; }
// DENS turns by detents: with mute keys held it moves their groups, otherwise all.
// The first detent of a hold undoes the press's mute toggle: the key was a target,
// not a mute. The control's word is an endless knob; the densities live in State.
void follow_density(State& s, const Controls& c) {
    if (s.dens_seen && c.value[kDens] == s.w_dens) return;
    s.w_dens = c.value[kDens];
    const u32 now = choice(c, kDens);
    if (!s.dens_seen) { s.dens_seen = 1; s.dens_choice = static_cast<u8>(now); return; }
    if (now == s.dens_choice) return;
    const i32 delta = static_cast<i32>(now) - static_cast<i32>(s.dens_choice);
    s.dens_choice = static_cast<u8>(now);
    bool any = false;
    for (u32 m = 0; m < 12; ++m)
        if (s.mute_down[m]) {
            any = true;
            s.dens[m] = static_cast<signed char>(clamp3(s.dens[m] + delta));
            if (!(s.mute_edit >> m & 1)) { s.mutes ^= static_cast<u16>(1u << m); s.mute_edit |= static_cast<u16>(1u << m); }
        }
    if (!any) s.dens_all = static_cast<signed char>(clamp3(s.dens_all + delta));
}
// Density thins a lane (ghosts first, then off-beats, accents last) or fills it
// with ghost notes and rolls; the bar's seeded RNG keeps it repeatable.
char density(State& s, u8 group, char ch, u32 pos) {
    const i32 d = clamp3(s.dens_all + s.dens[group < 12 ? group : 0]);
    if (!d) return ch;
    if (d < 0) {
        const u32 k = static_cast<u32>(-d);
        if (ch == 'g') return chance(s, k * 330) ? '.' : ch;
        if (ch == 'r' || ch == 't') return chance(s, k * 300) ? 'x' : ch;
        if (ch == 'x' || ch == 'f') return chance(s, pos ? k * 280 : k * 100) ? '.' : ch;
        if (ch == 'X') return chance(s, k * 60) ? '.' : ch;
        return ch;
    }
    const u32 k = static_cast<u32>(d);
    if (ch == '.') return chance(s, pos ? k * 90 : k * 40) ? 'g' : ch;
    if (ch == 'x' && (group == 4 || group == 10)) return chance(s, k * 80) ? 'r' : ch;   // hats, shaker
    return ch;
}
// Velocity: the pattern's level, shaped by where the hit falls in the beat and by the
// instrument (time keepers lean on the beat, off-grid snares sit back). ACCENT is the depth of
// all of it (pulsar-016): at 0 every hit plays at 100, like a machine without accents; at 100
// accents reach 127, plain hits 90, ghosts 26, and the beat positions take their full weight.
// Fills and builds swell. What depends only on the step is worked out once per step (Dyn).
struct Dyn { Beat b; i32 depth; i32 swell; bool one; };   // depth and swell in 1/256
const i32 kFlat = 100;
Dyn dyn_of(const State& s, const D::Genre& g, u32 accent_choice) {
    Dyn d;
    d.b = beat_of(g, s.step);
    d.depth = kDepth[accent_choice];
    u32 swell = 256;
    if (s.fill_active) swell = div100((84 + opxy::divide::quotient16(22u * s.step, g.spb)) * 256);
    if (s.build_bars && s.build_total) {
        const u32 done = (s.build_total - s.build_bars) * g.spb + s.step;
        swell = div100(swell * (78 + opxy::divide::quotient16(26 * done, s.build_total * g.spb)));
    }
    d.swell = static_cast<i32>(swell);
    d.one = s.step == 0;
    return d;
}
u32 dynamics(const Dyn& d, u8 group, char ch) {
    static const signed char kTime[4] = {0, -24, -8, -20}, kOpen[4] = {-6, -16, 0, -14}, kKick[4] = {0, -12, -6, -10},
                             kBack[4] = {0, -18, -10, -16}, kPerc[4] = {0, -16, -6, -12}, kTriplet[3] = {0, -16, -10};
    const signed char* table = group == 0 ? kKick : group <= 3 ? kBack : group == 4 || group == 6 || group == 10 ? kTime
                             : group == 5 ? kOpen : kPerc;
    // Four-step beats use the table; six-step beats (6/8, the 3 of 7/8 and 9/8) read it twice
    // with the second eighth a shade lower; three-step beats are triplets.
    static const u8 kSix[6] = {0, 1, 2, 3, 2, 3};
    const Beat& b = d.b;
    i32 off = b.len == 4 ? table[b.pos] : b.len == 6 ? table[kSix[b.pos]] - (b.pos == 4 ? 4 : 0)
            : b.len == 3 ? kTriplet[b.pos] : b.len == 2 ? table[b.pos * 2] : 0;
    if (group == 0 && d.one) off += 6;   // the one
    const i32 target = ch == 'X' ? 127 : ch == 'x' || ch == 'f' ? 90 : ch == 'g' ? 26 : 84;
    if (ch == 'g') off /= 2;
    i32 v = kFlat + (((target - kFlat) + off) * d.depth >> 8);
    v = v * d.swell >> 8;
    return static_cast<u32>(v < 1 ? 1 : v > 127 ? 127 : v);
}
// The hits of the current step, in ticks from its start.
void build_step(State& s, const Controls& c) {
    s.step_ready = 1;
    s.hit_count = 0;
    const D::Genre& g = playing(s);
    const u32 st = step_ticks(s, c);
    const Beat beat = beat_of(g, s.step);
    const u32 accent_choice = choice(c, kAccent);
    const u32 gen = choice(c, kGen);
    const u32 human = kHuman[gen];
    const u32 gm = s.vary_held ? 100 : kGenPercent[gen];
    const u32 swing = kGenreSwing && metre_of(g).tps == 60 && (beat.pos & 1) ? g.swing * st / 100 : 0;
    const Dyn dyn = dyn_of(s, g, accent_choice);
    const u32 late_range = kLate[gen];    // humanize: up to this many ticks late
    const u32 third = div3(st), gap = third < 9 ? third : 9;
    if (s.ending_bar) {
        if (s.step == 0) {
            add_hit(s, 0, voice_pad(s, D::voices[kVoiceKick]), kCrashVel[accent_choice]);
            add_hit(s, 0, voice_pad(s, D::voices[kVoiceCrash]), kCrashVel[accent_choice]);
        }
        return;
    }
    bool crash_in_pattern = false;
    if (s.pattern != kNoPattern) {
        const D::Pattern& p = D::patterns[s.pattern];
        const u32 at = s.offset + s.step;
        for (u32 l = 0; l < p.lanes; ++l) {
            const D::Lane& lane = D::lanes[p.first_lane + l];
            const D::Voice& v = D::voices[lane.voice];
            if (at >= static_cast<u32>(p.bars) * g.spb) break;
            char ch = D::steps[lane.offset + at];
            if (s.roll_held) {
                if (v.mutate == D::kMutHat) ch = 'r';
                else if (lane.voice == kVoiceSnare && (ch == 'x' || ch == 'X' || ch == 'f')) ch = 'r';
            }
            ch = mutate(s, v.mutate, ch, s.step, gm);
            ch = density(s, v.group, ch, beat.pos);
            if (ch == '.') continue;
            if (silenced(s, v.group)) continue;
            if (lane.voice == kVoiceCrash) crash_in_pattern = true;
            const u32 velocity = dynamics(dyn, v.group, ch);
            // r, t: two or three even hits in the step; f: a flam, a soft grace note on the
            // step and the hit up to 9 ticks (~20 ms at 120 BPM) after it.
            const bool flam = ch == 'f';
            const u32 hits = ch == 'r' || flam ? 2 : ch == 't' ? 3 : 1;
            const u8 pad = voice_pad(s, v);
            for (u32 h = 0; h < hits; ++h) {
                const u32 late = human ? below(s, late_range) : 0;
                u32 vel = velocity - (human ? velocity * below(s, human + 1) * 41 >> 14 : 0);   // up to human/400 softer
                if (hits > 1 && h + 1 < hits) vel = vel * (flam ? 141 : 200) >> 8;              // 55 % / 78 %
                const u32 at_tick = flam ? h * gap : hits == 2 ? h * st >> 1 : h * third;
                add_hit(s, swing + at_tick + late, pad, vel);
            }
        }
    }
    const bool crash_now = (s.crash && s.step == 0) || (s.crash_beat && beat.pos == 0);
    if (crash_now) {
        if (beat.pos == 0) s.crash_beat = 0;
        if (!crash_in_pattern && !silenced(s, D::voices[kVoiceCrash].group))
            add_hit(s, 0, voice_pad(s, D::voices[kVoiceCrash]), kCrashVel[accent_choice]);
    }
}
// FILL or END queued in the first half of the bar: a fill takes the second.
void half_bar(State& s) {
    const D::Genre& g = playing(s);
    const u16 fill = choose_fill(s, g, D::kFillLong, D::kFillShort);
    if (fill != kNoPattern && !s.ending_bar) {
        s.pattern = fill;
        s.offset = 0;
        s.fill_active = 1;
        s.prev_fill = D::patterns[fill].kind;
    }
    if (s.end_queued) { s.end_queued = 0; s.ending = 1; }
    s.fill_queued = 0;
}
// Where the clock stands: bar, step and tick from `pos`. A bar begins on a
// multiple of its length at the current RATE, counted from START, so a RATE
// change keeps Pulsar's bar lines on the project's; the step may jump or
// repeat. Under STUT the bar stands still and the beat loops; whatever passed
// meanwhile counts as one bar when the key is released.
void locate(State& s, const Controls& c) {
    if (s.ending_bar) return;
    const u32 st = step_ticks(s, c);
    const u32 bar = s.st_bar;
    // Mid-step: nothing but the tick moves (the caches say this st and bar placed s.tick).
    if (!s.stutter_held && st == s.loc_st && bar == s.loc_bar && s.tick + 1u < st) { ++s.tick; return; }
    const D::Genre& g = playing(s);
    if (!s.stutter_held) {
        // While the bar length stays the one bar_pos is a multiple of, the next bar line is
        // bar_pos + bar; a RATE or rhythm change (or a long STUT) divides once.
        const u32 since = s.pos - s.bar_pos;
        u32 aligned;
        if (bar == s.loc_bar && since < 2 * bar) aligned = since >= bar ? s.bar_pos + bar : s.bar_pos;
        else { aligned = s.pos - s.pos % bar; s.loc_bar = bar; }
        if (aligned > s.bar_pos) {
            s.bar_pos = aligned;
            ++s.bar;
            plan_bar(s, c);
            s.step = 0;
            s.step_ready = 0;
            if (s.ending_bar) { s.tick = 0; return; }
        } else if (aligned < s.bar_pos) {
            s.bar_pos = aligned;   // RATE halved: the same bar, now twice as long
        }
    }
    const u32 phase = s.pos - s.bar_pos;
    u32 step;
    if (phase < kFastPhase && st <= kFastStep) {   // a multiply by the step's reciprocal, exact in that range
        if (st != s.loc_st) { s.loc_st = st; s.loc_m = (1u << 20) / st + 1; }
        step = (phase * s.loc_m) >> 20;
    } else {
        step = phase / st;
    }
    s.tick = static_cast<u16>(phase - step * st);
    if (s.stutter_held) {
        const u32 from = s.stutter_from < g.spb ? s.stutter_from : 0;
        step = step >= from ? from + (step - from) % beat_of(g, from).len : step % g.spb;
    } else if (step >= g.spb) {
        step = g.spb - 1;
    }
    if (step == s.step) return;
    const u32 before = s.step;
    s.step = static_cast<u8>(step);
    s.step_ready = 0;
    const u32 half = half_step(g);
    if (!s.stutter_held && before < half && step >= half && (s.fill_queued || s.end_queued)) half_bar(s);
}
void stop(State& s) {
    s.running = 0;
    s.stopping = 0;
    s.step_ready = 0;
    s.hit_count = 0;
    s.hits_left = 0;
    s.fill_queued = s.end_queued = s.ending = s.ending_bar = 0;
    s.build_bars = s.after_build = 0;
    s.fill_in = s.after_fill_in = 0;
    s.stutter_held = 0;
}
// START: a new record on `note`, or a restart of the running bar.
void start(State& s, const Controls& c, u32 note, Plan& plan) {
    const D::Genre& g = playing(s);
    const u32 want = choice(c, kRhythm);
    if (s.running && s.root == note && !s.ending_bar && !s.stopping) {
        if (s.step == 0 && s.tick < step_ticks(s, c) / 2 && want == s.genre) {
            // Already on the downbeat (a START note at the loop point of a
            // pattern): keep the bar, only renew the record.
            plan.tones[0].pitch = kDummyPitch;
            plan.tones[0].velocity = 1;
            plan.tones[0].delay = kDummyDelay;
            plan.count = 1;
            s.start_held = 1;
            s.hold = static_cast<u8>(choice(c, kHold));
            return;
        }
        if (s.step >= g.spb / 2 || want != s.genre) {   // late, or another rhythm chosen: the next bar
            if (want != s.genre) s.pending_genre = static_cast<u8>(want);
            ++s.bar;
            plan_bar(s, c);
        }
        s.step = 0;                                     // early: the same bar again; the clock restarts here
        s.stutter_held = 0;
    } else {
        if (s.running && s.root != note) s.release_old = static_cast<u8>(s.root + 1);
        stop(s);
        s.running = 1;
        s.root = static_cast<u8>(note);
        switch_genre(s, want);
        s.seed = 0x50554C53u ^ (static_cast<u32>(s.genre) << 8) ^ (choice(c, kVar) << 16);
        s.bar = 0;
        s.step = 0;
        s.manual_var = static_cast<u8>(choice(c, kVar));
        s.fill_in = s.fill_armed;   // FILL armed while stopped: enter with a fill
        s.fill_armed = 0;
        s.after_fill_in = 0;
        plan_bar(s, c);
    }
    s.start_held = 1;
    s.hold = static_cast<u8>(choice(c, kHold));
    s.pos = s.bar_pos = 0;
    s.tick = 0;
    s.loc_bar = 0;   // the clock restarts: locate re-derives everything once
    build_step(s, c);
    s.hits_left = s.hit_count;
    plan.count = 0;
    for (u32 i = 0; i < s.hit_count && plan.count < max_tones; ++i) {
        Hit& h = s.hits[i];
        if (h.offset) continue;
        bool dup = false;
        for (u32 j = 0; j < plan.count; ++j) if (plan.tones[j].pitch == h.pitch) dup = true;
        if (dup) continue;
        Tone& t = plan.tones[plan.count++];
        t.pitch = h.pitch;
        t.velocity = h.velocity;
        t.delay = 0;
        h.done = 1;
        --s.hits_left;
    }
    if (!plan.count) {  // a silent first step still needs the record
        plan.tones[0].pitch = kDummyPitch;
        plan.tones[0].velocity = 1;
        plan.tones[0].delay = kDummyDelay;
        plan.count = 1;
    }
}
// One stock step: emit what is due, then move the clock.
void tick(State& s, const Controls& c) {
    ++s.ticks;
    if (s.crash_lamp) --s.crash_lamp;
    follow_density(s, c);
    if (!s.running) return;
    if (s.stopping) {
        if (--s.stopping == 0) { s.out.count = 0; s.out_ready = 1; stop(s); }
        return;
    }
    if (c.value[kHold] != s.w_hold) { s.w_hold = c.value[kHold]; s.hold = static_cast<u8>(choice(c, kHold)); }
    if (!s.hold && !s.start_held) { s.stop_now = 1; return; }   // HOLD switched off: the latch ends
    if (c.value[kRhythm] != s.w_rhythm) { s.w_rhythm = c.value[kRhythm]; s.want = static_cast<u8>(choice(c, kRhythm)); }
    const u32 want = s.want;
    s.pending_genre = want != s.genre ? static_cast<u8>(want) : kNone;
    if (!s.step_ready) { build_step(s, c); s.hits_left = s.hit_count; }
    Plan& p = s.out;
    p.count = 0;
    if (s.hits_left) for (u32 i = 0; i < s.hit_count && p.count < max_tones; ++i) {
        Hit& h = s.hits[i];
        if (h.done || h.offset > s.tick) continue;
        bool dup = false;
        for (u32 j = 0; j < p.count; ++j) if (p.tones[j].pitch == h.pitch) dup = true;
        if (dup) continue;  // the same pad twice in a tick: the next tick takes it
        Tone& t = p.tones[p.count++];
        t.pitch = h.pitch;
        t.velocity = h.velocity;
        t.delay = 0;
        h.done = 1;
        --s.hits_left;
    }
    if (p.count) s.out_ready = 1;
    if (s.ending_bar && s.tick == 0 && s.step == 0) s.stopping = 2;
    ++s.pos;
    locate(s, c);   // State now stands on the next tick, as the display and START read it
}
// The snapshot extension reads the settings of the Pulsar used last
// (snapshot.hpp): every step while running, after every key, and whenever an
// encoder moved since this instance published. The version is odd while the
// words are being written, so a reader on another path can retry.
void publish(State& s, const Controls& c) {
    // Running: once a step (that also carries encoder moves); stopped: when a word moved.
    bool changed = s.pub_pending || (s.running && s.tick == 0);
    if (s.running) { if (!changed) changed = c.value[s.ticks & 7] != s.pub_value[s.ticks & 7]; }   // one word a tick
    else for (u32 i = 0; i < 8 && !changed; ++i) changed = c.value[i] != s.pub_value[i];
    if (!changed) return;
    s.pub_pending = 0;
    volatile Published& p = published;
    u32 version = p.version + 1;
    if (!(version & 1)) ++version;   // odd: being written
    p.version = version;
    for (u32 i = 0; i < 8; ++i) { s.pub_value[i] = c.value[i]; p.value[i] = c.value[i]; }
    p.mutes = s.mutes;
    p.alt = s.alt;
    p.core = s.core;
    p.dens_all = s.dens_all;
    for (u32 m = 0; m < 12; ++m) p.dens[m] = s.dens[m];
    ++version;                       // even and never 0: published
    if (!version) version = 2;
    p.version = version;
}
}  // namespace

namespace {
State render_state;   // the renderer's own State, off the controller path's stack
Controls controls_of(const Published& p) {
    Controls c = {{0, 0, 0, 0, 0, 0, 0, 0}, 53, 0};
    for (u32 i = 0; i < 8; ++i) c.value[i] = p.value[i];
    return c;
}
void zero(State& s) {
    unsigned char* bytes = reinterpret_cast<unsigned char*>(&s);
    for (u32 i = 0; i < sizeof s; ++i) bytes[i] = 0;
}
void emit(const Plan& plan, u32 tick, Rendered* out, u32 capacity, u32& count) {
    for (u32 i = 0; i < plan.count; ++i) {
        const Tone& t = plan.tones[i];
        if (t.pitch == kDummyPitch || t.delay) continue;
        if (count < capacity) {
            out[count].tick = tick;
            out[count].pitch = t.pitch;
            out[count].velocity = t.velocity;
        }
        ++count;
    }
}
}  // namespace

// START pressed and held on a bar line of a fresh Pulsar with the published
// settings, then `ticks` player ticks: the plan and every Replace, in order.
// Hits of a tick are its Replace's tones, as the Rig in tests/engine.cpp
// records them, so the live stream and this render agree tick by tick.
Grid grid(const Published& p) {
    State& s = render_state;
    zero(s);
    const Controls c = controls_of(p);
    s.genre = static_cast<u8>(choice(c, kRhythm));
    const u32 st = step_ticks(s, c);
    const Grid g = {st, st * playing(s).spb};
    return g;
}

u32 render(const Published& p, u32 ticks, Rendered* out, u32 capacity) {
    State& s = render_state;
    zero(s);
    const Controls c = controls_of(p);
    s.lowest_key = static_cast<u8>(c.lowest_key);
    s.mutes = p.mutes;
    s.alt = p.alt;
    s.core = p.core;
    s.dens_all = p.dens_all;
    for (u32 m = 0; m < 12; ++m) s.dens[m] = p.dens[m];
    s.dens_seen = 1;
    s.dens_choice = static_cast<u8>(choice(c, kDens));
    u32 count = 0;
    Plan plan;
    start(s, c, c.lowest_key, plan);
    emit(plan, 0, out, capacity, count);
    for (u32 t = 0; t < ticks && s.running; ++t) {
        tick(s, c);
        if (!s.out_ready) continue;
        s.out_ready = 0;
        emit(s.out, t, out, capacity, count);
    }
    return count;
}

bool press(State& s, const Controls& c, u32 note, u32 velocity, Plan& plan) {
    plan.count = 0;
    if (note > 127) return false;
    const i32 key = static_cast<i32>(note) - static_cast<i32>(c.lowest_key);
    if (key < 0 || key >= static_cast<i32>(kKeys)) return false;
    s.lowest_key = static_cast<u8>(c.lowest_key);
    s.hold = static_cast<u8>(choice(c, kHold));
    ++s.event_drains;  // the SDK drains updates after a taken press
    s.pub_pending = 1;
    s.keys_down |= 1u << key;
    const D::Genre& g = playing(s);
    switch (key) {
    case kKeyStart: start(s, c, note, plan); break;
    case kKeyStop: if (s.running) s.stop_now = 1; break;
    case kKeyFill: if (s.running) s.fill_queued = 1; else s.fill_armed ^= 1; break;   // stopped: arm a fill-in
    case kKeyBreak: s.break_held = 1; break;
    case kKeyEnd: if (s.running && !s.ending && !s.ending_bar) s.end_queued = 1; break;   // also under HOLD (pulsar-016), as STOP ends it too
    case kKeyRoll: s.roll_held = 1; break;
    case kKeyBuild:   // two bars; a second tap during the first bar makes it four
        if (s.running && !s.ending_bar) {
            if (!s.build_bars) s.build_bars = s.build_total = 2;
            else if (s.build_total == 2) { s.build_bars = static_cast<u8>(s.build_bars + 2); s.build_total = 4; }
        }
        break;
    case kKeyCrash:
        s.crash_lamp = kHoldTicks;
        plan.tones[0].pitch = voice_pad(s, D::voices[kVoiceCrash]);
        plan.tones[0].velocity = static_cast<u8>(velocity > 127 ? 127 : velocity < 1 ? 100 : velocity);
        plan.tones[0].delay = 0;
        plan.count = 1;
        break;
    case kKeyStutter: {
        s.stutter_held = 1;
        s.stutter_from = static_cast<u8>(beat_of(g, s.step).start);
        break;
    }
    case kKeyDrop: s.drop_held = 1; break;
    case kKeyCore: s.core ^= 1; break;
    case kKeyVary: s.vary_held = 1; break;
    default: {
        const u32 m = static_cast<u32>(key) - kKeyMute0;
        if (c.shift) {   // Shift: the group's second voice; no mute, no hold rule, no density target
            s.alt ^= static_cast<u16>(1u << m);
            s.mute_down[m] = 0;
            s.mute_edit &= static_cast<u16>(~(1u << m));
            break;
        }
        s.mutes ^= static_cast<u16>(1u << m);   // at once: a recorded note mutes on its step
        s.mute_down[m] = s.ticks + 1;           // a long hold undoes it on release; a DENS turn undoes it now
        s.mute_edit &= static_cast<u16>(~(1u << m));
        break;
    }
    }
    return true;
}

bool release(State& s, u32 note) {
    ++s.event_drains;  // the SDK drains updates after every release
    const i32 key = static_cast<i32>(note) - static_cast<i32>(s.lowest_key);
    if (key < 0 || key >= static_cast<i32>(kKeys)) return false;
    s.pub_pending = 1;
    s.keys_down &= ~(1u << key);
    switch (key) {
    case kKeyStart:
        s.start_held = 0;
        if (s.hold) return true;  // latched: the record stays and keeps playing
        if (s.running && s.root == note) { stop(s); s.out_ready = 0; }
        return false;              // stock releases the record: the rhythm ends with the key
    case kKeyBreak: s.break_held = 0; if (s.running) s.crash_beat = 1; break;
    case kKeyRoll: s.roll_held = 0; break;
    case kKeyStutter: s.stutter_held = 0; s.loc_bar = 0; break;
    case kKeyDrop: s.drop_held = 0; break;
    case kKeyVary: s.vary_held = 0; break;
    case kKeyCrash: return false;  // stock ends the crash's record
    default:
        if (key >= static_cast<i32>(kKeyMute0)) {
            const u32 m = static_cast<u32>(key) - kKeyMute0;
            // Held past an eighth note without a density edit: momentary, the toggle undoes.
            if (s.mute_down[m] && !(s.mute_edit >> m & 1) && s.ticks - (s.mute_down[m] - 1) >= kHoldTicks) s.mutes ^= static_cast<u16>(1u << m);
            s.mute_down[m] = 0;
            s.mute_edit &= static_cast<u16>(~(1u << m));
        }
        break;
    }
    return true;  // START stays latched: its record keeps playing
}

// Every drain's first call is either an input event's (no clock) or a stock step's.
bool update(State& s, const Controls& c, Update& out) {
    if (s.drain_pos == 0) {
        if (s.event_drains) --s.event_drains;
        else tick(s, c);
        publish(s, c);
    }
    if (s.stop_now) {
        s.stop_now = 0;
        s.out_ready = 0;
        if (s.running) {
            out.root = s.root;
            out.mode = opxy::player::Replace;
            out.plan.count = 0;
            stop(s);
            s.drain_pos = static_cast<u8>((s.drain_pos + 1) & 7);
            return true;
        }
    }
    if (s.release_old) {
        out.root = static_cast<u32>(s.release_old - 1);
        out.mode = opxy::player::Replace;
        out.plan.count = 0;
        s.release_old = 0;
        s.drain_pos = static_cast<u8>((s.drain_pos + 1) & 7);
        return true;
    }
    if (s.out_ready) {
        s.out_ready = 0;
        out.root = s.root;
        out.mode = opxy::player::Replace;
        out.plan = s.out;
        s.drain_pos = static_cast<u8>((s.drain_pos + 1) & 7);
        return true;
    }
    s.drain_pos = 0;
    return false;
}

// Stock has dropped every record: the rhythm stops; mutes, second voices, CORE and densities stay.
void reset(State& s) {
    stop(s);
    s.break_held = s.roll_held = s.drop_held = s.vary_held = s.start_held = 0;
    s.stop_now = s.release_old = s.out_ready = 0;
    s.event_drains = s.drain_pos = 0;
    for (u32 i = 0; i < 12; ++i) s.mute_down[i] = 0;
    s.keys_down = 0;
    s.mute_edit = 0;
}

namespace {
// Header values hold four characters at the header's 20 px: the line shows full names.
// Rhythm codes come with the data (Genre::code): retro in capitals (RK1, WLTZ), modern
// in small letters (hous, tcno), so the pool shows where the eye is while turning.
const char* const kPoolNames[2] = {"RETRO", "MODERN"};
// The dial's scale: ticks on whole pixels from x 72 to 408, one per rhythm of a pool.
const u32 kScaleWidth = 408 - 72;
u32 needle_dx(u32 i, u32 count) { return count > 1 ? (kScaleWidth * i + (count - 1) / 2) / (count - 1) : 0; }
// The metre every line names, from the data: 4/4, 3/4, 12/8, 5/4, 6/8, 7/8, 9/8.
const char* metre(const D::Genre& g) { return metre_of(g).name; }
const char* const kFillNames[5] = {"off", "2", "4", "8", "16"};
const char* const kRateNames[3] = {"1/2", "x1", "x2"};
const char* const kPercent[5] = {"0", "25", "50", "75", "100"};
const char* const kGenNames[6] = {"off", "hum", "15", "30", "60", "100"};
const char kRoleLetters[] = "mipbu";   // modern VAR in the header: 3m, 8p (main intro peak break build)
const char* const kGroupCodes[12] = {"BD", "SD", "CP", "RM", "HH", "OH", "CY", "TM", "CG", "BL", "SH", "PC"};

// Muted groups end the line's right column: " M:BD HH" when they fit within `room`
// characters of `text`, else " M3".
void put_mutes(const State& s, char* text, char* p, u32 room) {
    const u32 m = muted(s);
    if (!m) { *p = 0; return; }
    u32 count = 0;
    for (u32 bits = m; bits; bits &= bits - 1) ++count;
    const u32 used = static_cast<u32>(p - text);
    if (used + 2 + count * 3 <= room) {   // " M:" + codes + spaces between = 3 * count + 2
        p = put(p, " M:");
        bool first = true;
        for (u32 g = 0; g < 12; ++g) {
            if (!(m >> g & 1)) continue;
            if (!first) *p++ = ' ';
            p = put(p, kGroupCodes[g]);
            first = false;
        }
    } else if (used + 2 + (count > 9 ? 2 : 1) <= room) {   // " M3", " M12"
        p = put(p, " M");
        p = put_num(p, count, 1);
    }
    *p = 0;
}
}

// What Pulsar's page shows (display.cpp draws it): the dots' lamps, their offsets, the
// status line's two columns and the eight header values. Built from State and Controls
// alone, so the engine test reads it without a renderer.
struct Page {
    u32 lit;                    // bit k: dot k shown (0..23 the keys, 24/25 the needles, 26 kick's ring)
    opxy::i16 dx[27];           // a shown dot's offset to the right of its authored place, whole pixels
    char left[24], right[24];   // the line's columns: a text slot holds 23 characters
    char values[8][8];          // the two-page header's values, four characters at 20 px
};
const u32 kColumn = sizeof(Page::left) - 1;

void compose(const State& s, const Controls& c, Page& d) {
    const u32 shown = s.running ? s.genre : choice(c, kRhythm);
    const D::Genre& g = genre_of(shown);
    const u32 var_choice = choice(c, kVar);
    // Header values: all eight, the SDK's two-page header shows both rows.
    {
        put(d.values[4], kGenNames[choice(c, kGen)]);
        put(d.values[5], kRateNames[choice(c, kRate)]);
        u32 m = 0;   // DENS: the held instrument's density ("HH-2"), or every group's ("+1")
        while (m < 12 && !s.mute_down[m]) ++m;
        char* p = m < 12 ? put(d.values[6], kGroupCodes[m]) : d.values[6];
        const i32 v = m < 12 ? s.dens[m] : s.dens_all;
        *p++ = v < 0 ? '-' : '+';
        put_num(p, static_cast<u32>(v < 0 ? -v : v), 1);
        put(d.values[7], choice(c, kHold) ? "on" : "off");
    }
    {
        const u32 knob = choice(c, kRhythm);
        put(d.values[0], genre_of(knob < D::kGenres ? knob : 0).code);
        if (g.mode == D::kRetro) {
            if (var_choice < g.vars) { d.values[1][0] = kVarLetters[var_choice]; d.values[1][1] = 0; }
            else put(d.values[1], retro_seq(g, var_choice)->name);
        } else if (var_choice == kVarAuto) put(d.values[1], "auto");
        else {
            const u32 vi = var_choice < g.vars ? var_choice : g.vars - 1;
            char* q = put_num(d.values[1], vi + 1, 1);
            const u32 role = variation(g, vi).kind;
            *q++ = kRoleLetters[role < 5 ? role : 0];
            *q = 0;
        }
        put(d.values[2], kFillNames[choice(c, kFill)]);
        put(d.values[3], kPercent[choice(c, kAccent)]);
    }
    // Lamps are the keys: dots 0..11 fill a lower-octave key while it is held or its
    // function runs; START flashes on the first step of every beat while the rhythm
    // plays, like a tempo lamp. Mutes are named at the end of the line.
    // Dots 24 and 25 are the dial's needles: the band of the pool the RHYTHM encoder
    // stands in carries its needle, Shift or not.
    const u32 knob = choice(c, kRhythm) < D::kGenres ? choice(c, kRhythm) : 0;
    const bool knob_modern = knob >= D::kRetroGenres;
    const u32 kNeedleRetro = 24, kNeedleModern = 25;
    const u32 pool = 1u << (knob_modern ? kNeedleModern : kNeedleRetro);
    // The needle stands over the tick of the rhythm under the encoder (artwork.py, tick_x).
    d.dx[knob_modern ? kNeedleModern : kNeedleRetro] = static_cast<opxy::i16>(
        needle_dx(knob_modern ? knob - D::kRetroGenres : knob, knob_modern ? D::kGenres - D::kRetroGenres : D::kRetroGenres));
    u32 lit = s.keys_down & 0xfffu & ~(1u << kKeyStart);
    if (s.crash_lamp) lit |= 1u << kKeyCrash;   // a crash tap is short: its lamp stays an eighth note
    // START flashes a step on every beat and two on the bar's first, so "one" stands out.
    if (s.running) {
        const Beat b = beat_of(g, s.step);
        if (!s.ending_bar && (b.pos == 0 || (b.index == 0 && b.pos == 1))) lit |= 1u << kKeyStart;
    }
    else if (s.keys_down >> kKeyStart & 1) lit |= 1u << kKeyStart;
    if (s.fill_queued || s.fill_active || s.fill_armed) lit |= 1u << kKeyFill;
    if (s.break_held) lit |= 1u << kKeyBreak;
    if (s.end_queued || s.ending || s.ending_bar) lit |= 1u << kKeyEnd;
    if (s.roll_held) lit |= 1u << kKeyRoll;
    if (s.build_bars || (s.after_build && s.fill_active)) lit |= 1u << kKeyBuild;
    if (s.stutter_held) lit |= 1u << kKeyStutter;
    if (s.drop_held) lit |= 1u << kKeyDrop;
    if (s.core) lit |= 1u << kKeyCore;
    if (s.vary_held) lit |= 1u << kKeyVary;
    // Dots 12..23 brighten a group's key while the group plays; a dark key is muted
    // (pulsar-016, decided after a device test: the shade read as the mute).
    // Shift held, the keys keep showing on/off and a ring of light around a MUTE key marks
    // its second voice (pulsar-019; 016-018 swapped the shade's meaning instead). The ring
    // is the lamp of the PLAY key in the same row seven keys to the left, slid right by
    // kRingShift: PLAY lamps are dark under Shift. Kick's ring is its own dot (26), as
    // START's lamp also carries the magic eye. The line lists the second voices.
    if (c.shift) {
        const u32 kRingKick = 26;
        const opxy::i16 kRingShift = 7 * 32;   // artwork.py: seven lower-row keys of 32 px
        u32 rings = 0;
        for (u32 m = 0; m < 12; ++m) {
            if (!(s.alt >> m & 1)) continue;
            if (m == 0) { rings |= 1u << kRingKick; continue; }
            rings |= 1u << m;
            d.dx[m] = kRingShift;
        }
        d.lit = rings | (~muted(s) & 0xfffu) << kKeyMute0 | pool;
        // "2ND" and the groups with their second voice, the left column first.
        char* p = put(d.left, "2ND");
        char* q = d.right;
        bool any = false;
        for (u32 m = 0; m < 12; ++m) {
            if (!(s.alt >> m & 1)) continue;
            any = true;
            if (static_cast<u32>(p - d.left) + 3 <= kColumn) {
                *p++ = ' ';
                p = put(p, kGroupCodes[m]);
            } else if (static_cast<u32>(q - d.right) + 3 <= kColumn) {
                if (q != d.right) *q++ = ' ';
                q = put(q, kGroupCodes[m]);
            }
        }
        if (!any) put(p, " -");
        return;
    }
    d.lit = lit | (~muted(s) & 0xfffu) << kKeyMute0 | pool;
    // The line, two columns (a text slot holds 23 characters). Stopped: the pool, the
    // place in it and the name on the left, tempo and metre on the right
    // ("RETRO 07/38 DISCO 1" "120 4/4", "MODERN 01/33 HOUSE" "123 4/4"). Running: name
    // and variation on the left, position and metre on the right ("WALTZ C" "004.2 3/4");
    // a rhythm waiting for the next bar from the other pool names the pool
    // ("HOUSE >RETRO REGGAE" "012.3"). Muted groups end the right column.
    char* p = d.left;
    if (!s.running) {
        const bool modern = shown >= D::kRetroGenres;
        const u32 at = modern ? shown - D::kRetroGenres : shown;
        const u32 total = modern ? D::kGenres - D::kRetroGenres : D::kRetroGenres;
        p = put(p, kPoolNames[modern]);
        *p++ = ' ';
        p = put_num(p, at + 1, 2);
        *p++ = '/';
        p = put_num(p, total, 2);
        *p++ = ' ';
        put_n(p, g.name, 10);   // at most 6 + 1 + 5 + 1 + 10 = 23
        char* q = put_num(d.right, g.bpm, 1);
        *q++ = ' ';
        q = put(q, metre(g));
        put_mutes(s, d.right, q, kColumn);
        return;
    }
    const bool other_pool = s.pending_genre != kNone
        && (s.pending_genre >= D::kRetroGenres) != (s.genre >= D::kRetroGenres);
    p = other_pool ? put_n(p, g.label, 7) : put_n(p, g.name, 10);
    *p++ = ' ';
    if (s.pending_genre != kNone) {   // at most 7 + 2 + 6 + 1 + 7 = 23
        *p++ = '>';
        if (other_pool) {
            p = put(p, kPoolNames[s.pending_genre >= D::kRetroGenres]);
            *p++ = ' ';
        }
        put_n(p, genre_of(s.pending_genre).label, 7);
    } else if (s.ending || s.ending_bar) {
        put(p, "END");
    } else if (s.build_bars) {
        put(p, "BUILD");
    } else if (s.fill_active) {   // at most 10 + 1 + 8
        put_n(p, s.pattern < D::kPatterns ? D::names[D::patterns[s.pattern].name] : "FILL", 8);
    } else if (g.mode == D::kRetro) {
        *p++ = kVarLetters[s.vi < 8 ? s.vi : 0];
        *p = 0;
    } else {
        put_n(p, D::names[variation(g, s.vi).name], 8);
    }
    char* q = put_num(d.right, (s.bar + 1u) % 1000, 3);
    *q++ = '.';
    q = put_num(q, beat_of(g, s.step).index + 1, 1);
    // The metre, when it fits beside the mutes: a muted group is shown nowhere else, so
    // its codes (or at least " M3") keep their room first.
    u32 groups = 0;
    for (u32 bits = muted(s); bits; bits &= bits - 1) ++groups;
    const u32 used = static_cast<u32>(q - d.right);
    const u32 mute_room = !groups ? 0 : used + 2 + groups * 3 <= kColumn ? 2 + groups * 3 : 4;
    const char* m = metre(g);
    u32 m_len = 0;
    while (m[m_len]) ++m_len;
    if (!other_pool && used + 1 + m_len + mute_room <= kColumn) {
        *q++ = ' ';
        q = put(q, m);
    }
    put_mutes(s, d.right, q, kColumn);
}
}  // namespace pulsar
