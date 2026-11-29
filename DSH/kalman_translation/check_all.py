import json, re, collections
pages = json.load(open('pages_h.json'))
trans = json.load(open('translations.json'))
TOK = re.compile(r'⟦[^⟧]+⟧')
bad = []
for p in pages:
    for u in p['units']:
        if u['whole_math'] or u['id'] not in trans:
            continue
        src = ''.join(s['s'] if s['t'] == 'text' else ('⟦' + s['id'] + '⟧' if s.get('img') else s['s']) for s in u['segs'])
        a = collections.Counter(TOK.findall(src)); b = collections.Counter(TOK.findall(trans[u['id']]))
        if a != b:
            bad.append((u['id'], dict(a), dict(b)))
print('units with token mismatch:', len(bad))
for x in bad[:15]:
    print(x)
json.dump([b[0] for b in bad], open('bad_tokens.json', 'w'))
