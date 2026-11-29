import json, re, os
pages = json.load(open('pages_h.json'))
trans = json.load(open('translations.json'))
tasks = json.load(open('tasks.json'))

def utext(u):
    o = ''
    for s in u['segs']:
        o += s['s'] if s['t'] == 'text' else ('⟦' + s['id'] + '⟧' if s.get('img') else s['s'])
    return o

old = {u['id']: u['text'] for t in tasks for u in t['units']}
items = []
for p in pages:
    for u in p['units']:
        if u['whole_math'] or u.get('in_table'):
            continue
        t = utext(u)
        if not t.strip() or re.fullmatch(r'\d{1,3}', t.strip()):
            continue
        if u['id'] in trans and old.get(u['id']) == t:
            continue
        items.append(dict(id=u['id'], text=t))
    h = p.get('header')
    if h:
        hid = h['id'] + '_t'
        if hid not in trans:
            items.append(dict(id=hid, text=h['title']))
print('patch units', len(items))
os.makedirs('work', exist_ok=True)
# split by 150 units
B = 150
for i in range(0, len(items), B):
    chunk = items[i:i + B]
    json.dump(chunk, open(f'work/patch_{i//B:02d}.json', 'w'), ensure_ascii=False, indent=1)
print('patch files', (len(items) + B - 1) // B)
