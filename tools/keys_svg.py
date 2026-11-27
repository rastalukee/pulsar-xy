"""Writes docs/images/keys.svg, Pulsar's key map on the OP-XY's two rows of round keys: python tools/keys_svg.py"""
from pathlib import Path

P = 62            # key pitch
X0, R = 70, 21
UP_Y, LO_Y = 150, 222
W, H = X0 * 2 + 13 * P, 330
INK, MUTED, BG = '#1d1d1f', '#6e6e73', '#ffffff'
TAP, HOLD, MUTE = '#ff9500', '#ffd60a', '#8e8e93'

lower = ['F', 'G', 'A', 'B', 'C', 'D', 'E']
upper = {'F#': 0.5, 'G#': 1.5, 'A#': 2.5, 'C#': 4.5, 'D#': 5.5}   # sits over the boundary after slot n
play_lo = {'F': 'START', 'G': 'STOP', 'A': 'FILL', 'B': 'BUILD', 'C': 'CORE', 'D': 'CRASH', 'E': 'END'}
play_up = {'F#': 'BREAK', 'G#': 'DROP', 'A#': 'ROLL', 'C#': 'STUT', 'D#': 'VARY'}
mute = dict(zip(['F', 'F#', 'G', 'G#', 'A', 'A#', 'B', 'C', 'C#', 'D', 'D#', 'E'],
                ['KICK', 'SNARE', 'CLAP', 'RIM', 'HAT', 'OHAT', 'CYM', 'TOM', 'CONGA', 'BELL', 'SHAKE', 'PERC']))

s = [f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {W} {H}" width="{W}" height="{H}" '
     f'font-family="Helvetica, Arial, sans-serif">',
     f'<rect width="{W}" height="{H}" rx="14" fill="{BG}"/>',
     f'<text x="{X0 - R}" y="34" font-size="20" font-weight="700" fill="{INK}">Pulsar on the OP-XY keyboard</text>',
     f'<text x="{X0 - R}" y="58" font-size="13" fill="{MUTED}">The track\'s lowest octave performs the rhythm (PLAY), '
     f'the next one mutes groups of instruments (MUTE).</text>']


def key(x, y, fill, name, func, above):
    s.append(f'<circle cx="{x}" cy="{y}" r="{R}" fill="{fill}" stroke="{INK}" stroke-width="1.5"/>')
    s.append(f'<text x="{x}" y="{y + 4}" font-size="11" text-anchor="middle" fill="{INK}">{name}</text>')
    ty = y - R - 9 if above else y + R + 17
    s.append(f'<text x="{x}" y="{ty}" font-size="11.5" font-weight="700" text-anchor="middle" fill="{INK}">{func}</text>')


for octave in range(2):
    base = X0 + octave * 7 * P
    for i, n in enumerate(lower):
        x = base + i * P
        if octave == 0:
            key(x, LO_Y, TAP, n, play_lo[n], False)
        else:
            key(x, LO_Y, MUTE, n, mute[n], False)
    for n, at in upper.items():
        x = base + at * P
        if octave == 0:
            key(x, UP_Y, HOLD, n, play_up[n], True)
        else:
            key(x, UP_Y, MUTE, n, mute[n], True)

# The case's line between D and E (Pulsar draws it too), and the octave boundary.
dx = X0 + 5.5 * P
s.append(f'<line x1="{dx}" y1="{LO_Y - 8}" x2="{dx}" y2="{LO_Y + 8}" stroke="{MUTED}" stroke-width="2"/>')
bx = X0 + 6.5 * P
s.append(f'<line x1="{bx}" y1="88" x2="{bx}" y2="262" stroke="{MUTED}" stroke-width="1" stroke-dasharray="4 4"/>')
s.append(f'<text x="{X0 + 3 * P}" y="96" font-size="13" font-weight="700" text-anchor="middle" fill="{INK}">PLAY</text>')
s.append(f'<text x="{X0 + 10 * P}" y="96" font-size="13" font-weight="700" text-anchor="middle" fill="{INK}">MUTE</text>')

# Legend.
ly = 296
for i, (fill, text) in enumerate([(TAP, 'tap: acts once'), (HOLD, 'hold: acts while held'),
                                  (MUTE, 'tap: toggle mute · hold > 1/8: mute while held · Shift+tap: 2nd voice')]):
    x = X0 - R + [0, 150, 330][i]
    s.append(f'<circle cx="{x + 8}" cy="{ly}" r="8" fill="{fill}" stroke="{INK}" stroke-width="1"/>')
    s.append(f'<text x="{x + 22}" y="{ly + 4}" font-size="12" fill="{INK}">{text}</text>')
s.append('</svg>')
(Path(__file__).resolve().parent.parent / 'docs' / 'images' / 'keys.svg').write_text('\n'.join(s) + '\n', encoding='utf-8', newline='\n')
print('ok', W, H)
