#!/usr/bin/env python3
"""Checks every crews/*.json and writes include/CustomCrews.hpp.

A crew is plain data: names, colours and a few small pictures drawn with
letters. Nothing in a crew file runs on the clock."""
import json, pathlib, re, sys
ROOT = pathlib.Path(__file__).resolve().parent.parent
PARTS = ['legs', 'shoe', 'sock', 'line', 'torso', 'stripe', 'belt', 'arm', 'hand']
LIMITS = {'head': (16, 16), 'tail': (8, 12), 'badge': (8, 8)}
TAKEN = {'Builders', 'Robots', 'Astronauts'}
problems, warnings = [], []

def colour(text, where):
    if not isinstance(text, str) or not re.fullmatch(r'#[0-9a-fA-F]{6}', text): problems.append(f'{where}: "{text}" is not a colour such as #f08a30'); return (255, 0, 255)
    return tuple(int(text[i:i + 2], 16) for i in (1, 3, 5))
pack = lambda c: f'0x{(c[0] >> 3) << 11 | (c[1] >> 2) << 5 | c[2] >> 3:04x}'
luma = lambda c: .3 * c[0] + .59 * c[1] + .11 * c[2]
far = lambda a, b: abs(luma(a) - luma(b)) + sum(abs(p - q) for p, q in zip(a, b)) / 6
PAPERS = {'Site': (16, 28, 32), 'Amber': (20, 14, 8), 'Ice': (8, 14, 40), 'Paper': (238, 232, 218)}

def crew(path):
    w, data = path.name, json.loads(path.read_text(encoding='utf-8')); slug = re.sub(r'\W', '_', path.stem)
    extra = set(data) - {'name', 'inks', 'colors', 'head', 'tail', 'badge', 'members'}
    if extra: problems.append(f'{w}: unknown {", ".join(sorted(extra))}')
    names = data.get('name', {})
    for l in ('en', 'pt', 'es'):
        n = names.get(l, '')
        if not 1 <= len(n) <= 14: problems.append(f'{w}: name.{l} needs 1 to 14 letters')
        if re.search(r'[^A-Za-z0-9 \-áéíóúâêôãõñüç]', n): problems.append(f'{w}: the clock cannot draw a letter in name.{l}')
    inks = data.get('inks', {}); keys = list(inks)
    if not 1 <= len(keys) <= 16 or any(not re.fullmatch('[a-z]', k) for k in keys): problems.append(f'{w}: inks are 1 to 16 lower-case letters')
    for p in PARTS:
        if p not in data.get('colors', {}): problems.append(f'{w}: colors.{p} is missing')
    arts = {}
    for part, (mw, mh) in LIMITS.items():
        rows = data.get(part, [])
        if part == 'head' and not rows: problems.append(f'{w}: head is missing')
        if rows and (len({len(r) for r in rows}) > 1 or len(rows[0]) > mw or len(rows) > mh): problems.append(f'{w}: {part} must be a rectangle of at most {mw} x {mh}')
        bad = set(''.join(rows)) - set(keys) - {'.'}
        if bad: problems.append(f'{w}: {part} uses {" ".join(sorted(bad))}, which inks does not name')
        arts[part] = rows
    if problems: return None
    text = lambda rows: ''.join('.' if c == '.' else chr(97 + keys.index(c)) for c in ''.join(rows))
    art = lambda p: f'{{{len(arts[p][0])},{len(arts[p])},"{text(arts[p])}"}}' if arts[p] else '{0,0,""}'
    members = data.get('members') or [{}]
    if len(members) > 6: problems.append(f'{w}: at most 6 members')
    out, rows = [], []
    for i, m in enumerate(members):
        if set(m) - {'inks', 'colors'} or set(m.get('inks', {})) - set(keys) or set(m.get('colors', {})) - set(PARTS): problems.append(f'{w}: member {i + 1} changes something the crew does not have')
        ik = {k: colour(v, f'{w} inks.{k}') for k, v in {**inks, **m.get('inks', {})}.items()}; co = {k: colour(v, f'{w} colors.{k}') for k, v in {**data['colors'], **m.get('colors', {})}.items() if k in PARTS}
        out.append(f'constexpr uint16_t {slug}Inks{i}[]={{{",".join(pack(ik[k]) for k in keys)}}};')
        c = {k: pack(v) for k, v in co.items()}; z = '0'
        rows.append(f'{{"{names["en"]}",Drawn,{c["legs"]},{c["shoe"]},{c["sock"]},{c["line"]},{c["torso"]},{c["stripe"]},{c["belt"]},{z},{z},{z},{z},{z},{c["arm"]},{c["hand"]},{art("head")},{art("tail")},{art("badge")},{slug}Inks{i},')
        # At least two big parts have to stand out from each background.
        body = ''.join(arts['head']).replace('.', ''); main = ik[max(set(body), key=body.count)]
        for name, paper in PAPERS.items():
            seen = sum(far(x, paper) > 45 for x in (main, co['torso'], co['legs'], co['line']))
            if seen < 2: warnings.append(f'{w}: member {i + 1} is hard to see on the {name} theme')
            if far(co['arm'], paper) < 30: warnings.append(f'{w}: the arms of member {i + 1} fade into the {name} theme')
    out.append(f'constexpr Outfit {slug}Team[]={{\n    ' + ',\n    '.join(r + 'nullptr,0}' for r in rows) + '\n};')
    return names, out, rows[0] + f'{slug}Team,{len(rows)}}}'

def main():
    done = [crew(p) for p in sorted((ROOT / 'crews').glob('*.json'))]
    seen = [d[0]['en'] for d in done if d]
    for n in seen:
        if n in TAKEN or seen.count(n) > 1: problems.append(f'The name {n} is taken')
    for x in warnings: print('Warning:', x)
    for x in problems: print('Problem:', x)
    if problems: return 1
    nl = ' \\\n    '
    (ROOT / 'include/CustomCrews.hpp').write_text('#pragma once\n// Written by tools/make-crew.py from crews/*.json. Change those files instead.\nnamespace themes {\n' + '\n'.join('\n'.join(d[1]) for d in done) + '\n}\n#define CUSTOM_CREWS ' + nl.join(['', *(d[2] + ',' for d in done)]).lstrip()
        + '\n#define CUSTOM_CREW_NAMES ' + nl.join(f'{{"{d[0]["en"]}","{d[0]["pt"]}","{d[0]["es"]}"}},' for d in done if len(set(d[0].values())) > 1) + '\n', encoding='utf-8')
    print(f'{len(done)} crews:', ', '.join(seen)); return 0
if __name__ == '__main__': sys.exit(main())
