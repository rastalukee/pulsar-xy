"""Generates panel.svg.fragment, the Pulsar player page (480 x 220) in the OP-XY screen idiom:
black background, the stock grey ramp, one device font, filled silhouettes instead of outlines.

    py machines/pulsar/artwork.py

Composition: the face of a 70s/80s preset rhythm box, drawn the way the stock screens draw
objects (tempo's metronome, tape's cassette: flat filled shapes, no frames around groups).

1. Readout (pulsar-013, "Dial"): the glass of a radio tuning scale. Two bands of ticks, one per
   rhythm of each pool: RETRO above the status line, MODERN below it. The status line (18 px) is
   two text slots, as a slot holds 23 characters (1.1): the left column starts at the scale's
   first tick (x 72), the right one ends at its last (x 408; display.cpp measures it). The band
   of the pool the RHYTHM encoder stands in carries the needle, over the tick of the chosen
   rhythm: dot 24 = RETRO needle, dot 25 = MODERN needle, drawn at the first tick and moved in
   whole pixels (ticks sit on whole pixels so the needle meets them). A magic eye on the right
   closes on every beat: part of dot 0 (START).
2. Keyboard: 24 light round keys in the device's two rows (upper row with the E-F and B-C gaps),
   position = physical key. Each key carries a pictogram of its function. PLAY pictograms reuse
   the device's own vocabulary where OP-XY has a symbol with the same meaning (the key legends
   printed on the natural keys = step components, and the transport icons), so that nothing on
   this page reads as a different OP-XY function: play triangle and stop square (transport).
   The step-component legends printed on the natural keys are not reused (pulsar-016): they sit
   on other physical keys, so the screen would contradict the case. Every other function gets a
   simple symbol that resembles no OP-XY legend: loop arrow (STUT), note with tremolo slashes
   (ROLL), die (VARY), broken bar (BREAK), down arrow (DROP), half-full vessel (FILL), crescendo
   hairpin (BUILD), final bar line (END), cymbal with splash (CRASH), ring with core (CORE).
   The stair icons are OP-XY's ramp up/down and the spiky star looks like its spark icons, so
   neither is used. MUTE instruments on the right: kick drum with beater, snare, clapping hands,
   rim stick, closed and open hi-hat, cymbal, tom, conga, cowbell, maraca, triangle (none of
   them matches an OP-XY legend; the single splayed hand = hold is avoided: the clap is two
   mirrored hands with impact ticks). Lower row = tap, upper = hold.
3. Lamps: every PLAY key has a small lamp below it, like the button lamps of a preset rhythm
   box. PLAY lamp `pulsar_dot_k` lights while the key is held or its function runs; START
   flashes on every beat as the tempo lamp; all PLAY lamps go dark while Shift is held.
   MUTE keys have no lamp: the key shade is the state. The key is drawn dark grey and its dot
   `pulsar_dot_12+m` is a light disc over it, under the pictogram: light = the group plays,
   dark = muted, Shift or not; with Shift held a ring of light around a MUTE key marks its
   second voice (pulsar-019: the PLAY lamps, dark under Shift, slide onto the MUTE keys; kick's
   ring is dot 26).
   Pictograms on MUTE keys are ink only: stripes are gaps between ink bands, so they show the
   key's own shade; the status line names no mutes (1.1.1).

Contract (open-xy docs/api.md, "A player's own drawn page", SDK 1.26; docs/display.md, Artwork):
Pulsar draws its page as a synth draws its screen. Nodes 0..7 and text slots 0..15 are the SDK's
two-page header block (copied from `sdk.py new --controls 8`; display.cpp calls page_header).
Dot k (0..23 = key k, 0 = lowest F; 24/25 the needles; 26 kick's Shift ring) is node 8 + k,
`pulsar_node_<8+k>`: a circle or filled path with explicit fill/stroke and
transform="matrix(1 0 0 1 x y)", its origin written to art.hpp, which display.cpp places (shown)
or hides each frame. The line's columns are text slots 16 and 17; palette entry 0 is parked off
screen (every node keeps its authored paint). Authored SVG subset: g/rect/circle/ellipse/line/polyline/polygon/path/text,
explicit fill on every leaf, font on every text, numbers with <= 4 decimals, no styles or
references. Paths use only M/L/C/Z (the stock files never use arc commands). ASCII only; the
device parser has no text-anchor, so labels are centred from the font's advance widths.
"""
import math
from pathlib import Path

# Stock OP-XY grey ramp (the eight header steps) and the readout white.
K = '#000000'
G2, G3, G4, G5, G7 = '#323232', '#4B4B4B', '#646464', '#7D7D7D', '#AFAFAF'
WHITE = '#F0F0F0'
FONT = 'UniversNextPro-Light'

# Advance widths of the device font (UniversNextPro-Light, em = 1) for centring labels.
ADV = {'a': 0.536, 'b': 0.581, 'c': 0.522, 'd': 0.581, 'e': 0.532, 'f': 0.318, 'g': 0.589, 'h': 0.574, 'i': 0.235,
       'j': 0.235, 'k': 0.513, 'l': 0.235, 'm': 0.894, 'n': 0.574, 'o': 0.571, 'p': 0.581, 'q': 0.581, 'r': 0.345,
       's': 0.48, 't': 0.325, 'u': 0.574, 'v': 0.512, 'w': 0.82, 'x': 0.506, 'y': 0.507, 'z': 0.445, ' ': 0.28}

# Key order = F F# G G# A A# B C C# D D# E (player.cpp, enum Key), then the MUTE octave.
# CORE sits on C and END on E (pulsar-010: END moved to the last lower-row key).
PLAY = ['start', 'break', 'stop', 'drop', 'fill', 'roll', 'build', 'core', 'stut', 'crash', 'vary', 'end']
MUTE = ['kick', 'snare', 'clap', 'rim', 'hat', 'ohat', 'cym', 'tom', 'conga', 'bell', 'shake', 'perc']
LOWER_INDEX = {0: 0, 2: 1, 4: 2, 6: 3, 7: 4, 9: 5, 11: 6}   # lower-row key -> slot in the row of seven
UPPER_EDGE = {1: 1, 3: 2, 5: 3, 8: 5, 10: 6}                # upper-row key -> boundary it sits over

X0, PITCH, R = 16, 32, 9.5           # 14 lower keys every 32 px; upper keys on the boundaries
UPPER_Y, LOWER_Y = 165, 188          # key centres: rows packed like the device's
ICON_SCALE = 0.7                     # pictograms are drawn for a 13 px key
HALO = (R + 1.2, R + 2.8)            # the key's lamp: a ring of light around it (pulsar-018)
SOCKET = G3
LABEL_SIZE, UPPER_LABEL_Y, LOWER_LABEL_Y = 8, 151, 209
PILL_SIZE = 9
# Key captions: short words on the PLAY side, the status line's group codes on the MUTE side
# (the shift line `2ND BD SD` names the same groups), so captions stay small and the two halves read apart.
CAPTION = {'break': 'brk', 'build': 'bld', 'crash': 'crsh',
           'kick': 'bd', 'snare': 'sd', 'clap': 'cp', 'rim': 'rm', 'hat': 'hh', 'ohat': 'oh', 'cym': 'cy',
           'tom': 'tm', 'conga': 'cg', 'bell': 'bl', 'shake': 'sh', 'perc': 'pc'}
DIVIDERS = [(207.25, 187.25, 1.5, 16.5)]   # a short line between CRSH (D) and END (E), as printed on the OP-XY (1.1.1)
BEZEL = (3, 40, 474, 103, 11)        # x, y, w, h, corner: the radio's frame around the glass
GLASS = (7, 44, 466, 95, 8)         # the tuning-scale glass
LINE_Y = 95                          # 18 px status line between the two bands
SCALE_X = (72, 408)                  # ticks span the text's centred field (player.cpp kScaleWidth)
RETRO_RULE, MODERN_RULE = 70, 108    # the bands' scale rules: retro ticks rise from it, modern ticks hang
EYE = (447, 92, 20)                  # magic eye: centre, radius
GRILLE = (37, 92)                    # speaker grille between the band buttons
# Family names on the scale, like the stations printed on a radio's glass (gen_patterns.py order).
FAMILY_NAMES = {'retro': ['beat', 'waltz', 'odd', 'swing', 'ballroom', 'latin', 'ska'],
                'modern': ['house', 'techno', 'breaks', 'club']}
POOL_DOT = {'retro': 24, 'modern': 25}  # the needles, dots beyond the 24 keys
RING_KICK = 26                       # Shift: the ring marking kick's second voice (the others borrow PLAY lamps)
DOTS = 27
FIRST_DOT = 8                        # nodes 0..7: the header's bar; dot k = node FIRST_DOT + k
LEFT_TEXT, RIGHT_TEXT = 16, 17       # text slots 0..15: the header's
SCALE_LINE_X = (72, 408)             # the line's columns: the left starts, the right ends (display.cpp)
HOME = {}                            # dot -> its node's authored origin, written to art.hpp


def pool_sizes():
    """Rhythms per pool, read from the generated data: one tick per rhythm."""
    import re
    hpp = Path(__file__).with_name('patterns.hpp').read_text(encoding='utf-8')
    total = int(re.search(r'kGenres = (\d+);', hpp).group(1))
    retro = int(re.search(r'kRetroGenres = (\d+);', hpp).group(1))
    return retro, total - retro
BEZ = 0.5523                         # cubic circle constant


def num(v):
    s = f'{round(v, 2):g}'
    return '0' if s == '-0' else s


def key_geometry(k):
    octave, n = divmod(k, 12)
    if n in LOWER_INDEX:
        return True, X0 + (LOWER_INDEX[n] + 7 * octave) * PITCH + PITCH / 2
    return False, X0 + (UPPER_EDGE[n] + 7 * octave) * PITCH


def text_width(value, size):
    return sum(ADV.get(c, 0.55) for c in value) * size


# --- geometry: absolute path data around a local origin, cubic curves only ---

def rot(points, deg):
    if not deg:
        return points
    c, s = math.cos(math.radians(deg)), math.sin(math.radians(deg))
    return [(x * c - y * s, x * s + y * c) for x, y in points]


def poly(points):
    return 'M' + ' L'.join(f'{num(x)} {num(y)}' for x, y in points) + ' Z'


def rect(x, y, w, h):
    return poly([(x, y), (x + w, y), (x + w, y + h), (x, y + h)])


def bar(x1, y1, x2, y2, w):
    """A filled bar of width w between two points (a stroke drawn as a shape)."""
    ang = math.atan2(y2 - y1, x2 - x1)
    nx, ny = -math.sin(ang) * w / 2, math.cos(ang) * w / 2
    return poly([(x1 + nx, y1 + ny), (x2 + nx, y2 + ny), (x2 - nx, y2 - ny), (x1 - nx, y1 - ny)])


def ellipse(cx, cy, rx, ry, deg=0, reverse=False):
    kx, ky = BEZ * rx, BEZ * ry
    pts = [(rx, 0), (rx, ky), (kx, ry), (0, ry), (-kx, ry), (-rx, ky), (-rx, 0), (-rx, -ky), (-kx, -ry), (0, -ry),
           (kx, -ry), (rx, -ky), (rx, 0)]
    if reverse:
        pts = pts[::-1]
    pts = [(x + cx, y + cy) for x, y in rot(pts, deg)]
    d = f'M{num(pts[0][0])} {num(pts[0][1])}'
    for i in range(1, 13, 3):
        d += ' C' + ' '.join(f'{num(x)} {num(y)}' for x, y in pts[i:i + 3])
    return d + ' Z'


def circ(cx, cy, r, reverse=False):
    return ellipse(cx, cy, r, r, 0, reverse)


def ring(cx, cy, r_out, r_in):
    # Inner contour wound the other way: a hole under the nonzero fill rule.
    return circ(cx, cy, r_out) + ' ' + circ(cx, cy, r_in, reverse=True)


def rrect(x, y, w, h, r):
    k = BEZ * r
    p = [(x + r, y), (x + w - r, y), (x + w - r + k, y), (x + w, y + r - k), (x + w, y + r),
         (x + w, y + h - r), (x + w, y + h - r + k), (x + w - r + k, y + h), (x + w - r, y + h),
         (x + r, y + h), (x + r - k, y + h), (x, y + h - r + k), (x, y + h - r),
         (x, y + r), (x, y + r - k), (x + r - k, y), (x + r, y)]
    d = f'M{num(p[0][0])} {num(p[0][1])}'
    for i in range(1, 17, 4):
        d += f' L{num(p[i][0])} {num(p[i][1])} C' + ' '.join(f'{num(px)} {num(py)}' for px, py in p[i + 1:i + 4])
    return d + ' Z'


def band(y1, y2, top_half, top_y, bottom_half, bottom_y):
    """Horizontal slice y1..y2 of a symmetric trapezoid (half-widths at top_y and bottom_y): drum bodies
    are cut into ink bands, so the gaps show the key colour whatever shade the key has."""
    def h(y):
        return top_half + (bottom_half - top_half) * (y - top_y) / (bottom_y - top_y)
    return poly([(-h(y1), y1), (h(y1), y1), (h(y2), y2), (-h(y2), y2)])


def loop_arrow():
    """An open ring, clockwise, with an arrowhead at its end: repeat."""
    r_out, r_in, a0, a1, steps = 8.5, 5.9, 120, 400, 28
    pt = lambda r, a: (r * math.cos(math.radians(a)), r * math.sin(math.radians(a)))
    outer = [pt(r_out, a0 + (a1 - a0) * i / steps) for i in range(steps + 1)]
    inner = [pt(r_in, a1 - (a1 - a0) * i / steps) for i in range(steps + 1)]
    mid = (r_out + r_in) / 2
    tip = pt(mid, a1 + 32)
    head = [pt(mid + 4.2, a1), tip, pt(mid - 4.2, a1)]
    return poly(outer + inner) + ' ' + poly(head)


def star(n, r_out, r_in):
    pts = []
    for i in range(2 * n):
        r = r_out if i % 2 == 0 else r_in
        a = math.pi * i / n - math.pi / 2
        pts.append((r * math.cos(a), r * math.sin(a)))
    return poly(pts)


# --- pictograms: (path, layer) in a 20 px box; 'ink' is drawn on the key, 'cut' in the key colour.
# A ('text', value, size, baseline_dy) item is a word in the device font, as the `rnd` legend is on the device.

def icon(name):
    I, C = 'ink', 'cut'
    return {
        # Transport (OP-XY play / stop buttons and the tbuttons screen icons).
        'start': [(poly([(-6, -8), (8.5, 0), (-6, 8)]), I)],
        'stop': [(rect(-6.5, -6.5, 13, 13), I)],
        # Own symbols (pulsar-016): 010-015 borrowed the step-component legends pulse, multiply
        # and rnd, but those are printed on other physical keys of the OP-XY, so the screen
        # contradicted the case. Loop arrow = the beat repeats (STUT), a note with tremolo
        # slashes = a roll (ROLL), a die = random variation (VARY).
        'stut': [(loop_arrow(), I)],
        'roll': [(ellipse(-3, 5.5, 4.2, 2.9, -20), I), (rect(0.2, -9.5, 1.9, 15), I),
                 (bar(-4.5, -1.5, 6.5, -4.5, 1.7), I), (bar(-4.5, -5, 6.5, -8, 1.7), I), (bar(-4.5, 2, 6.5, -1, 1.7), I)],
        'vary': [(rrect(-8, -8, 16, 16, 3), I)] + [(circ(x, y, 1.7), C) for x, y in ((-4, -4), (4, -4), (0, 0), (-4, 4), (4, 4))],
        # No OP-XY counterpart: simple symbols that match no OP-XY legend.
        'break': [(poly([(-9.5, -3.5), (1.5, -3.5), (-1, 0), (1, 0), (-2, 3.5), (-9.5, 3.5)]), I),          # a bar snapped in two
                  (poly([(4, -3.5), (9.5, -3.5), (9.5, 3.5), (0.5, 3.5), (3.5, 0), (1.5, 0)]), I)],
        'drop': [(poly([(-2.5, -9), (2.5, -9), (2.5, 0.5), (8, 0.5), (0, 9), (-8, 0.5), (-2.5, 0.5)]), I)],
        'fill': [(rect(-7, -8, 14, 16), I), (rect(-5.5, -6.5, 11, 7), C)],                                  # a vessel half full
        'build': [(bar(-8.5, 0, 8.5, -6.5, 2.2), I), (bar(-8.5, 0, 8.5, 6.5, 2.2), I)],                     # crescendo hairpin
        'end': [(rect(-5, -9, 2, 18), I), (rect(0, -9, 5, 18), I)],                                          # final bar line
        'crash': [(ellipse(0, 3, 10, 2.4), I), (ellipse(0, 1.3, 3.2, 1.8), I),                             # cymbal with a splash
                  (bar(-6.5, -3, -9, -8, 1.8), I), (bar(0, -3.5, 0, -9.5, 1.8), I), (bar(6.5, -3, 9, -8, 1.8), I)],
        'core': [(ring(0, 0, 8.5, 6), I), (circ(0, 0, 3), I)],
        'kick': [(ring(0, 0, 9, 6.5), I), (rect(-1, 0, 2, 9), I), (circ(0, -0.5, 2.6), I)],                  # drum head and beater
        'snare': [(rect(-9.5, -5, 19, 2.4), I), (rect(-9.5, -1.7, 19, 3.3), I), (rect(-9.5, 2.8, 19, 2.2), I)],
        'clap': [(poly([(-8, 9), (-8, -2), (-5, -7), (-2, -2), (-1, 9)]), I),                                # two hands, impact ticks
                 (poly([(8, 9), (8, -2), (5, -7), (2, -2), (1, 9)]), I),
                 (bar(-3, -9.5, -1.5, -6.5, 1.5), I), (bar(0, -10.5, 0, -7.5, 1.5), I), (bar(3, -9.5, 1.5, -6.5, 1.5), I)],
        'rim': [(ring(0, 0, 9, 6.5), I), (bar(-3, 10, 10, -5, 2.4), I)],                                     # stick across the rim
        'hat': [(ellipse(0, -2.5, 9.5, 2), I), (ellipse(0, 0.3, 9.5, 2), I), (rect(-0.9, 1, 1.8, 8), I),
                (ellipse(0, 9, 4, 1.3), I)],
        'ohat': [(ellipse(0.5, -6, 9.5, 2, -10), I), (ellipse(0, 0.3, 9.5, 2), I), (rect(-0.9, -8, 1.8, 17), I),
                 (ellipse(0, 9, 4, 1.3), I)],
        'cym': [(ellipse(0, -4, 10, 2.2), I), (ellipse(0, -5.5, 3, 1.6), I), (rect(-0.9, -4, 1.8, 13), I),
                (ellipse(0, 9, 4, 1.3), I)],
        'tom': [(band(-8, -5, 8.5, -8, 7.5, 8), I), (band(-4, 4.5, 8.5, -8, 7.5, 8), I), (band(5.5, 8, 8.5, -8, 7.5, 8), I)],
        'conga': [(band(-10, -7.5, 5, -10, 6.5, -6), I),
                  (poly([(-6.31, -6.5), (6.31, -6.5), (6.5, -6), (7.5, -1), (7, 5), (6, 10), (-6, 10), (-7, 5), (-7.5, -1),
                         (-6.5, -6)]), I)],
        'bell': [(band(-7, -4.5, 5, -7, 8.5, 9), I), (band(-3.5, 9, 5, -7, 8.5, 9), I), (rect(-2, -10, 4, 3.5), I)],
        'shake': [(ellipse(2.5, -3, 5.5, 7, 25), I), (bar(-0.5, 2.5, -6.5, 9.5, 2.8), I)],                   # maraca
        'perc': [(bar(0, -8.5, 8.5, 7, 2.2), I), (bar(8.5, 7, -5, 7, 2.2), I), (bar(0, -8.5, -6.2, 2.8, 2.2), I),  # triangle, open corner, beater
                 (bar(4, -1.5, 9.5, -9, 1.8), I)],
    }[name]


# The SDK's two-page header block (sdk.py new --controls 8): a cover over the stock header, the
# stepped bar (nodes 0..7) and the bright and grey title and value texts (slots 0..15).
HEADER_SHADES = ['#000000', '#323232', '#4B4B4B', '#646464', '#7D7D7D', '#969696', '#AFAFAF', '#CDCDCD']
HEADER_TEXTS = [(5, 10, '#CBCBCB', 10), (125, 10, '#CBCBCB', 10), (245, 10, '#000000', 10), (365, 10, '#000000', 10),
                (65, 17.4, '#CBCBCB', 20), (185, 17.4, '#CBCBCB', 20), (305, 17.4, '#000000', 20), (425, 17.4, '#000000', 20),
                (5, 33, '#5A5A5A', 10), (125, 33, '#5A5A5A', 10), (245, 33, '#5A5A5A', 10), (365, 33, '#5A5A5A', 10),
                (65, 33, '#707070', 13), (185, 33, '#707070', 13), (305, 33, '#707070', 13), (425, 33, '#707070', 13)]
parts = ['<g id="pulsar_panel">', '<!-- SDK two-page header: keep this block before machine artwork below y=38. -->',
         '<path d="M0,0 L480,0 L480,38 L0,38 Z" fill="#000000"/>']
for i, shade in enumerate(HEADER_SHADES):
    parts.append(f'<path id="pulsar_node_{i}" transform="matrix(1 0 0 1 {60 * i} 0)" d="M0,0 L60,0 L60,20 L0,20 Z" '
                 f'fill="{shade}" stroke="{shade}" stroke-width="0.5"/>')
for i, (x, y, fill, size) in enumerate(HEADER_TEXTS):
    parts.append(f'<text id="pulsar_text_{i}" transform="matrix(1 0 0 1 {x:g} {y:g})" fill="{fill}" '
                 f'font-family="{FONT}" font-size="{size}px">-</text>')
parts.append(f'<rect x="0" y="38" width="480" height="182" fill="{K}"/>')


def shift(d, dx, dy, k=1):
    """Path data scaled by k about the origin, then moved by (dx, dy): pairs of numbers after M/L/C."""
    import re
    out, toks = [], re.findall(r'[MLCZ]|-?\d+(?:\.\d+)?', d)
    i, pair = 0, []
    for t in toks:
        if t in 'MLCZ':
            out.append(t)
            continue
        pair.append(float(t))
        if len(pair) == 2:
            out.append(f'{num(pair[0] * k + dx)} {num(pair[1] * k + dy)}')
            pair = []
    return ' '.join(out).replace('M ', 'M').replace('L ', 'L').replace('C ', 'C')


def node_id(dot, at):
    """A dot's node: its id, its origin kept for art.hpp."""
    HOME[dot] = at
    return f'pulsar_node_{FIRST_DOT + dot}'


def path(d, fill, stroke=None, width=0, identity=None, at=None):
    i = f' id="{identity}"' if identity else ''
    t = f' transform="matrix(1 0 0 1 {num(at[0])} {num(at[1])})"' if at else ''
    s = f' stroke="{stroke}" stroke-width="{num(width)}"' if stroke else ''
    parts.append(f'<path{i}{t} d="{d}" fill="{fill}"{s}/>')


def circle(cx, cy, r, fill, stroke=None, width=0, identity=None):
    s = f' stroke="{stroke}" stroke-width="{num(width)}"' if stroke else ''
    if identity:   # a bound dot: origin in the transform, as the display contract requires
        parts.append(f'<circle id="{identity}" transform="matrix(1 0 0 1 {num(cx)} {num(cy)})" cx="0" cy="0" r="{num(r)}" fill="{fill}"{s}/>')
    else:
        parts.append(f'<circle cx="{num(cx)}" cy="{num(cy)}" r="{num(r)}" fill="{fill}"{s}/>')


def text(x, y, value, size, fill, anchor='middle', identity=None):
    i = f' id="{identity}"' if identity else ''
    if anchor == 'middle':
        x -= text_width(value, size) / 2
    parts.append(f'<text{i} transform="matrix(1 0 0 1 {num(x)} {num(y)})" fill="{fill}" font-family="{FONT}" font-size="{size:g}">{value}</text>')


def grille(cx, cy, fill):
    """Speaker grille: concentric rings of holes, one path."""
    d = circ(cx, cy, 1.6)
    for radius, count in ((6, 6), (12, 12), (18, 18)):
        for i in range(count):
            a = 2 * math.pi * i / count + (math.pi / count if radius == 12 else 0)
            d += ' ' + circ(cx + radius * math.cos(a), cy + radius * math.sin(a), 1.6)
    path(d, fill)


def tick_x(i, count):
    """A tick's x on whole pixels; player.cpp (needle_dx) computes the same."""
    x0, x1 = SCALE_X
    return x0 + ((x1 - x0) * i + (count - 1) // 2) // (count - 1)


def family_starts(pool):
    """First rhythm of every family in a pool (scale.json, written by tools/gen_patterns.py)."""
    import json
    return set(json.loads(Path(__file__).with_name('scale.json').read_text(encoding='utf-8'))[pool]['family_starts'])


def ticks(count, y_short, y_long, long_down, starts):
    """One band: a tick per rhythm, long (away from the text) where a family begins."""
    d = []
    for i in range(count):
        x = tick_x(i, count)
        if long_down:
            y1, y2 = y_short, (y_long if i in starts else y_short + 6)
        else:
            y1, y2 = (y_long if i in starts else y_short - 6), y_short
        d.append(rect(x - 0.75, y1, 1.5, y2 - y1))
    return ' '.join(d)


def pill_path(x, y, w, h):
    return rrect(x, y, w, h, h / 2)


def eye_ring(gap_deg, r_out, r_in, steps=36):
    """Ring of the magic eye with a gap at the top, as a polygon (no arcs)."""
    cx, cy, _ = EYE
    a0, a1 = -90 + gap_deg / 2, 270 - gap_deg / 2
    outer = [(cx + r_out * math.cos(math.radians(a0 + (a1 - a0) * i / steps)),
              cy + r_out * math.sin(math.radians(a0 + (a1 - a0) * i / steps))) for i in range(steps + 1)]
    inner = [(cx + r_in * math.cos(math.radians(a1 - (a1 - a0) * i / steps)),
              cy + r_in * math.sin(math.radians(a1 - (a1 - a0) * i / steps))) for i in range(steps + 1)]
    return poly(outer + inner)


# 1. Readout: the radio's frame and glass, two pool bands with station-like family names,
#    band buttons, speaker grille, magic eye.
RETRO_N, MODERN_N = pool_sizes()
path(rrect(*BEZEL), G2)
path(rrect(*GLASS), K, G4, 1)
upper = ticks(RETRO_N, RETRO_RULE, RETRO_RULE - 13, False, family_starts('retro'))   # short 6 px, a family's first 13
lower = ticks(MODERN_N, MODERN_RULE, MODERN_RULE + 13, True, family_starts('modern'))
rules = rect(SCALE_X[0] - 4, RETRO_RULE, SCALE_X[1] - SCALE_X[0] + 8, 1) + ' ' + rect(SCALE_X[0] - 4, MODERN_RULE - 1, SCALE_X[1] - SCALE_X[0] + 8, 1)
path(upper + ' ' + rules, G4)
path(lower, G4)
for pool, count, y in (('retro', RETRO_N, RETRO_RULE - 18), ('modern', MODERN_N, MODERN_RULE + 23)):
    starts = sorted(family_starts(pool))
    for f, first in enumerate(starts):
        last = (starts[f + 1] if f + 1 < len(starts) else count) - 1
        x1, x2 = tick_x(first, count), tick_x(last, count)
        name = FAMILY_NAMES[pool][f] if f < len(FAMILY_NAMES[pool]) else ''
        if x2 - x1 < text_width(name, 7):    # too narrow for its name: start at the family's first tick
            text(x1 - 1, y, name, 7, G5, 'start')
        else:
            text((x1 + x2) / 2, y, name, 7, G5)
PILLS = {'retro': (13, 49, 48, 16), 'modern': (13, 115, 48, 16)}
for name, (x, y, w, h) in PILLS.items():
    path(pill_path(x, y, w, h), G3)
    text(x + w / 2, y + h / 2 + 3.2, name, PILL_SIZE, G7)
grille(*GRILLE, G3)
NEEDLES = {'retro': (47, 76, True), 'modern': (102, 136, False)}   # y top, y bottom, head at top
for name, (y1, y2, head_top) in NEEDLES.items():   # one needle per band, a dot each, at tick 0
    x0 = SCALE_X[0]
    stem = rect(-1, 0, 2, y2 - y1)
    hy = 0 if head_top else y2 - y1
    head = poly([(-4, hy), (4, hy), (0, hy + (6 if head_top else -6))])
    path(stem + ' ' + head, WHITE, WHITE, 0.5, identity=node_id(POOL_DOT[name], (x0, y1)), at=(x0, y1))
ex, ey, er = EYE
circle(ex, ey, er + 3, G3)
circle(ex, ey, er, G2)
path(eye_ring(100, er - 2, 9), G4)
circle(ex, ey, 6.5, K)
text(SCALE_LINE_X[0], LINE_Y, 'PULSAR', 18, WHITE, 'start', f'pulsar_text_{LEFT_TEXT}')
text(SCALE_LINE_X[1] - 24, LINE_Y, '1.1', 18, WHITE, 'start', f'pulsar_text_{RIGHT_TEXT}')

# 2. Keys with pictograms and captions; 3. lamps: a ring of light around each PLAY key (bound dots).
for k in range(24):
    lower, cx = key_geometry(k)
    cy = LOWER_Y if lower else UPPER_Y
    label_y = LOWER_LABEL_Y if lower else UPPER_LABEL_Y
    name = (PLAY + MUTE)[k]
    if k < 12:   # PLAY: a light key in a socket ring; the ring is its lamp
        path(ring(0, 0, HALO[1], HALO[0]), SOCKET, at=(cx, cy))
        halo = ring(0, 0, HALO[1], HALO[0])
        if k == 0:     # START: tempo lamp and the closing eye, one dot
            halo += ' ' + shift(eye_ring(20, EYE[2] - 2, 9), -cx, -cy)
        path(halo, WHITE, WHITE, 0.3, identity=node_id(k, (cx, cy)), at=(cx, cy))
        circle(cx, cy, R, G7)
    else:        # MUTE: dark key = second voice; the dot is the light disc of the first voice
        circle(cx, cy, R, G4)
        circle(cx, cy, R, G7, G7, 0.5, node_id(k, (cx, cy)))
    for item in icon(name):
        path(shift(item[0], 0, 0, ICON_SCALE), K if item[1] == 'ink' else G7, at=(cx, cy))
    text(cx, label_y, CAPTION.get(name, name), LABEL_SIZE, G5)
# Shift: a ring around a MUTE key = its second voice. PLAY lamps k = 1..11 slide 224 px right onto
# MUTE key 12 + k (player.cpp, kRingShift); kick's ring is its own dot, as START's lamp carries the eye.
_, kick_x = key_geometry(12)
path(ring(0, 0, HALO[1], HALO[0]), WHITE, WHITE, 0.3, identity=node_id(RING_KICK, (kick_x, LOWER_Y)), at=(kick_x, LOWER_Y))
path(' '.join(rect(*r) for r in DIVIDERS), G4)   # the case's line between D and E, under the D# key
text(X0 + 4 * PITCH, UPPER_LABEL_Y, 'play', LABEL_SIZE, G4)    # in the upper row's E-F gaps
text(X0 + 11 * PITCH, UPPER_LABEL_Y, 'mute', LABEL_SIZE, G4)

# Palette entry 0, parked off screen: the frame needs one; every node keeps its authored paint.
parts.append(f'<circle id="pulsar_palette_0" cx="640" cy="0" r="1" fill="{WHITE}" stroke="{WHITE}" stroke-width="1"/>')
parts.append('</g>')
svg = '\n'.join(parts) + '\n'
Path(__file__).with_name('panel.svg.fragment').write_text(svg, encoding='utf-8', newline='\n')
print('panel.svg.fragment:', len(parts), 'elements,', len(svg), 'bytes')

# art.hpp: where display.cpp finds the dots' nodes, the line's slots and columns (generated).
assert sorted(HOME) == list(range(DOTS)), sorted(HOME)
for dot, (x, y) in HOME.items():
    assert x == int(x) and y == int(y), (dot, x, y)   # whole pixels: the needle meets the ticks
hpp = [
    '// Generated by artwork.py with panel.svg.fragment: do not edit.',
    '#pragma once',
    '',
    'namespace pulsar { namespace art {',
    f'const opxy::u32 kHeaderNode = 0, kFirstDot = {FIRST_DOT}, kDots = {DOTS};',
    f'const opxy::u32 kLeftText = {LEFT_TEXT}, kRightText = {RIGHT_TEXT};',
    f'const opxy::i32 kLineLeft = {SCALE_LINE_X[0]}, kLineRight = {SCALE_LINE_X[1]}, kLineY = {LINE_Y};',
    "// Each dot's authored origin in whole pixels: 0..23 the keys, 24/25 the needles at the first tick, 26 kick's ring.",
    'const opxy::i16 dot_x[kDots] = {' + ', '.join(str(int(HOME[d][0])) for d in range(DOTS)) + '};',
    'const opxy::i16 dot_y[kDots] = {' + ', '.join(str(int(HOME[d][1])) for d in range(DOTS)) + '};',
    '}}',
    '']
Path(__file__).with_name('art.hpp').write_text('\n'.join(hpp), encoding='utf-8', newline='\n')
print('art.hpp:', DOTS, 'dots')
