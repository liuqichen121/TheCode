#!/usr/bin/env python3
"""Merge batch outputs into translations.json and report coverage."""
import json, glob, sys, os

pages = json.load(open('pages_h.json'))
want = set()
for p in pages:
    for u in p['units']:
        if not u['whole_math']:
            want.add(u['id'])
    if p.get('header'):
        want.add(p['header']['id'] + '_t')

out = {}
bad = []
for f in sorted(glob.glob('work/out_*.json')):
    try:
        d = json.load(open(f))
    except Exception as e:
        bad.append((f, str(e)))
        continue
    for k, v in d.items():
        if not isinstance(v, str) or not v.strip():
            bad.append((f, k))
            continue
        out[k] = v
missing = sorted(want - set(out))
extra = sorted(set(out) - want)
json.dump(out, open('translations.json', 'w'), ensure_ascii=False, indent=0)
print('translated', len(out), '/', len(want), 'missing', len(missing), 'extra', len(extra), 'bad files', bad[:3])
if missing:
    print('missing sample', missing[:20])
if extra:
    print('extra sample', extra[:10])
