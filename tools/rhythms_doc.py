"""Writes docs/rhythms.md from machines/pulsar/patterns.hpp and scale.json: python tools/rhythms_doc.py"""
import json, re
from pathlib import Path

repo = Path(__file__).resolve().parent.parent
root = repo / 'machines' / 'pulsar'
src = (root / 'patterns.hpp').read_text(encoding='utf-8')
body = src[src.index('const Genre genres[kGenres] = {'):]
body = body[:body.index('};')]
rx = re.compile(r'\{"([^"]*)", "([^"]*)", (k\w+), (\d+), (\d+), (\d+), (\d+), \d+, (\d+), \d+, (\d+), "([^"]*)", (\d+)\}')
genres = rx.findall(body)
assert len(genres) == 78, len(genres)
mbody = src[src.index('const Metre metres[kMetres] = {'):]
mbody = mbody[:mbody.index('};')]
metres = re.findall(r'\{"([^"]+)", \d+, \d+, \d+, \{', mbody)
scale = json.loads((root / 'scale.json').read_text(encoding='utf-8'))
fam = {'retro': ['beat', 'waltz', 'odd', 'swing', 'ballroom', 'latin', 'ska'],
       'modern': ['house', 'techno', 'breaks', 'club']}

out = ['# Pulsar rhythms', '',
       'Every rhythm RHYTHM offers, in dial order. The dial on the screen names the families; **code** is the short',
       'name in the header above RHYTHM, **label** the name on the status line. Tempo is the rhythm\'s own suggestion',
       '(shown while stopped); Pulsar always plays at the project tempo. **Vars** is how many variations VAR offers',
       '(plus *auto*, the auto-arrangement); **fills** how many fills Pulsar chooses from. Generated from',
       '`machines/pulsar/patterns.hpp`.', '']
for pool, lo, hi, title in (('retro', 0, 45, 'Retro rhythms (45)'), ('modern', 45, 78, 'Modern genres (33)')):
    starts = sorted(scale[pool]['family_starts'])
    out += [f'## {title}', '', '| # | Family | Code | Label | Name | Metre | Tempo | Vars | Fills | Swing |',
            '| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |']
    for i in range(lo, hi):
        label, name, mode, spb, beats, swing, bpm, nvar, nfill, code, metre = genres[i]
        k = i - lo
        f = max(j for j, s in enumerate(starts) if s <= k)
        family = fam[pool][f] if f < len(fam[pool]) else ''
        first = k in starts
        out.append(f'| {k + 1} | {"**" + family + "**" if first else ""} | `{code}` | {label} | {name} | {metres[int(metre)]} | '
                   f'{bpm} | {nvar} | {nfill} | {swing + "%" if int(swing) else "-"} |')
    out.append('')
out += ['Swing: the genre\'s built-in swing, used only when `kGenreSwing = 1` in `player.cpp` (off by default:',
        'Pulsar follows the project\'s swing; see the [manual](manual.md#not-yet-confirmed-on-a-device)).', '']
(repo / 'docs' / 'rhythms.md').write_text('\n'.join(out), encoding='utf-8', newline='\n')
print('rows', sum(1 for l in out if l.startswith('| ') and l[2].isdigit()))
