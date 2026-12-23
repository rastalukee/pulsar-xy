// SPDX-License-Identifier: MIT
// Pulsar's own page (SDK 1.26, "A player's own drawn page"): the SDK compiles this
// after player.cpp, in the player's unit, so it reads State. compose() (player.cpp)
// says what the page shows; this draws it on the artwork's nodes (artwork.py, art.hpp):
// the two-page header, the 27 dots (keys' lamps and discs, the needles, kick's ring),
// each shown at its place plus its offset or hidden, and the line's two columns.
#include "display.h"
#include "art.hpp"

namespace pulsar {
inline void display_reset(DisplayState& display) { display.header.reset(); }

namespace {
// Advance widths of the device font (UniversNextPro-Light) at the line's 18 px, in
// tenths of a pixel, for the characters the right column uses: it ends on the scale's
// last tick, so its start is its end less its width. An estimate; it moves only where
// the column starts, never where it ends against the left one.
opxy::i32 advance(char ch) {
    if (ch >= '0' && ch <= '9') return 100;   // tabular figures, 0.556 em
    switch (ch) {
    case ' ': return 50;
    case '.': case ':': return 50;
    case '/': return 54;
    case '-': return 60;
    case 'I': return 45;
    case 'M': return 140;
    case 'C': case 'D': case 'H': case 'O': return 125;
    case 'B': case 'P': case 'R': case 'S': case 'T': return 105;
    default: return 115;
    }
}

opxy::i32 width_tenths(const char* text) {
    opxy::i32 width = 0;
    for (; *text; ++text) width += advance(*text);
    return width;
}
}  // namespace

inline void display(DisplayState& display, const State& state, const opxy::player::Controls& controls,
                    const opxy::PlayerScreenInput& input, Frame& frame) {
    using namespace opxy::draw;
    Page page = {};
    compose(state, controls, page);
    // The header the SDK drew on the dot page: the definition's labels, compose's values.
    static const char* const titles[8] = {"rhythm", "var", "fill", "accent", "gen", "rate", "dens", "hold"};
    page_header(display.header, input, frame, titles, page.values, art::kHeaderNode);
    for (opxy::u32 k = 0; k < art::kDots; ++k) {
        if (page.lit >> k & 1)
            place(frame, art::kFirstDot + k, (art::dot_x[k] + page.dx[k]) * unit, art::dot_y[k] * unit, unit, 0, Paint::keep);
        else
            hide(frame, art::kFirstDot + k);
    }
    text(frame, art::kLeftText, art::kLineLeft * unit, art::kLineY * unit, unit, page.left);
    const opxy::i32 right_x = (art::kLineRight * 10 - width_tenths(page.right)) * unit / 10;
    text(frame, art::kRightText, right_x, art::kLineY * unit, unit, page.right);
}
}  // namespace pulsar
