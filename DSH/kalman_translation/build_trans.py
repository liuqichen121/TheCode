#!/usr/bin/env python3
"""Rebuild id->zh translations by matching source TEXT (robust to id shifts)."""
import json, glob, re, collections

# text -> zh from all translated batches
trans = json.load(open('translations.json'))
by_text = {}
for f in sorted(glob.glob('work/batch_*.json')):
    b = json.load(open(f))
    for page in b:
        for u in page['units']:
            if u['id'] in trans:
                by_text.setdefault(u['text'], trans[u['id']])

pages = json.load(open('pages_h.json'))
out = {}
missing = []
for p in pages:
    for u in p['units']:
        if u['whole_math'] or u.get('in_table'):
            continue
        t = ''.join(s['s'] if s['t'] == 'text' else ('⟦' + s['id'] + '⟧' if s.get('img') else s['s'])
                    for s in u['segs'])
        if not t.strip() or re.fullmatch(r'\d{1,3}', t.strip()):
            continue
        if t in by_text:
            out[u['id']] = by_text[t]
        else:
            missing.append((u['id'], t))
    h = p.get('header')
    if h and h['title'] in by_text:
        out[h['id'] + '_t'] = by_text[h['title']]
    elif h:
        missing.append((h['id'] + '_t', h['title']))
json.dump(out, open('translations_final.json', 'w'), ensure_ascii=False, indent=0)
json.dump([dict(id=i, text=t) for i, t in missing], open('work/patch_missing.json', 'w'), ensure_ascii=False, indent=1)
print('matched', len(out), 'missing', len(missing))
for i, t in missing[:12]:
    print(' ', i, t[:70])
