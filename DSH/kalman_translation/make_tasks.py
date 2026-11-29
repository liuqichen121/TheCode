#!/usr/bin/env python3
"""Split units into translation batches; handle page headers, page numbers, TOC lines."""
import json, re, math

pages = json.load(open('pages.json'))


def unit_text(u):
    out = ''
    for s in u['segs']:
        if s['t'] == 'text':
            out += s['s']
        else:
            out += '⟦' + s['id'] + '⟧' if s.get('img') else s['s']
    return out


DOTS = re.compile(r'\.\s?\.\s?\.')
for p in pages:
    p['header'] = None
    for u in p['units']:
        if u['bbox'][1] < 90 and u['bbox'][3] < 90 and (u['bbox'][2] - u['bbox'][0]) > 300:
            t = unit_text(u).strip()
            m = re.match(r'^(\d+)\s+(.*)$', t) or re.match(r'^(.*?)\s+(\d+)$', t)
            if m:
                if re.match(r'^\d+\s', t):
                    pno, title = m.group(1), m.group(2)
                else:
                    title, pno = m.group(1), m.group(2)
                p['header'] = dict(id=u['id'], page_no=pno, title=title, bbox=u['bbox'],
                                    size=u['size'], bold=u['bold'], font=u['font'])
                p['units'] = [x for x in p['units'] if x['id'] != u['id']]
            break
    # page numbers (standalone numeric unit in the header/footer strip)
    for u in list(p['units']):
        t = unit_text(u).strip()
        if re.fullmatch(r'\d{1,3}', t) and (u['bbox'][3] < 90 or u['bbox'][1] > 780):
            p['units'] = [x for x in p['units'] if x['id'] != u['id']]
    p['toc'] = {}
    for u in p['units']:
        t = unit_text(u)
        if len(DOTS.findall(t)) >= 3 and re.search(r'\d+\s*$', t):
            m = re.match(r'^(.*?)((?:\s*\.){3,}\s*)(\d+)\s*$', t)
            if m:
                p['toc'][u['id']] = m.group(3)      # page number to right-align
                u['toc_no'] = m.group(3)
json.dump(pages, open('pages_h.json', 'w'), ensure_ascii=False)

tasks = []
for p in pages:
    us = []
    for u in p['units']:
        if u['whole_math']:
            continue
        t = unit_text(u)
        if not t.strip():
            continue
        us.append(dict(id=u['id'], text=t))
    if p['header']:
        us.insert(0, dict(id=p['header']['id'] + '_t', text=p['header']['title']))
    if us:
        tasks.append(dict(page=p['page'], units=us))
json.dump(tasks, open('tasks.json', 'w'), ensure_ascii=False, indent=1)
print('pages with tasks', len(tasks), 'units', sum(len(t['units']) for t in tasks),
      'toc', sum(len(p['toc']) for p in pages))

MAXC = 15000
batches, cur, curc = [], [], 0
for t in tasks:
    c = sum(len(u['text']) for u in t['units'])
    if cur and curc + c > MAXC:
        batches.append(cur); cur, curc = [], 0
    cur.append(t); curc += c
if cur:
    batches.append(cur)
import os, glob
if os.environ.get('WRITE_BATCHES') == '1':
  for f in glob.glob('work/batch_*.json'):
    os.remove(f)
for i, b in enumerate(batches):
    if os.environ.get('WRITE_BATCHES') != '1':
        break
    json.dump(b, open(f'work/batch_{i:02d}.json', 'w'), ensure_ascii=False, indent=1)
print('batches', len(batches), 'sizes', [sum(len(u['text']) for t in b for u in t['units']) for b in batches])
