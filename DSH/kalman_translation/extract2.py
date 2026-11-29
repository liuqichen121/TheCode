#!/usr/bin/env python3
"""Extract translation units (block-level, with inline math tokens).

Segments per unit:
  {"t":"text","s": "..."}      -> to translate
  {"t":"math","s":"...","id":"p12u3m0","img":true,"bbox":[...]}  -> kept, token ⟦id⟧
  {"t":"math","s":"...","img":false}                              -> inline plain math, kept literally

A unit whose whole content is math is emitted as a single full-block image segment.
Outputs pages.json. Snippet PNGs are produced later by render.py from the source PDF.
"""
import json, re
import pymupdf

doc = pymupdf.open('book.pdf')

MATH_FONTS = ('CMMI', 'CMSY', 'CMEX', 'CMR', 'CMBX', 'CMMIB', 'MSAM', 'MSBM', 'EUSM', 'EUFM', 'SFCC')
MATH_CHARS = set('αβγδεζηθικλμνξπρστυφχψωΑΒΓΔΘΛΞΠΣΦΨΩ−±×÷≤≥≈≠∞∑∏∫√∂∆∇∈∉⊂⊃∩∪→←↔⇒⇔∥⊥⋯…′″ˆ˙˜¯°⋅·')
STRUCT_CHARS = set('∑∏∫√∫∂∇∞≈≤≥≠±×÷')
CJK = re.compile(r'[\u4e00-\u9fff]')


def span_is_math(s):
    f = s['font']
    if f.startswith(MATH_FONTS):
        return True
    t = s['text'].strip()
    if not t:
        return False
    m = sum(1 for ch in t if ch in MATH_CHARS)
    return m / len(t) > 0.2


def block_lines(b):
    return [l for l in b['lines'] if any(s['text'].strip() for s in l['spans'])]


def build_segments(lines):
    """Alternating text/math clusters in reading order."""
    clusters = []  # dict(math, spans, bbox)
    for li, line in enumerate(lines):
        if li > 0:
            clusters.append(dict(kind='br'))
        for s in line['spans']:
            if not s['text']:
                continue
            m = span_is_math(s)
            if clusters and clusters[-1]['kind'] == 'math' and m:
                prev = clusters[-1]
                # contiguous on the same baseline?
                if s['bbox'][0] - prev['bbox'][2] < 3.2 and abs(s['bbox'][3] - prev['bbox'][3]) < 4.5:
                    prev['spans'].append(s)
                    prev['bbox'] = (min(prev['bbox'][0], s['bbox'][0]), min(prev['bbox'][1], s['bbox'][1]),
                                    max(prev['bbox'][2], s['bbox'][2]), max(prev['bbox'][3], s['bbox'][3]))
                    continue
            if clusters and clusters[-1]['kind'] == 'text' and not m:
                prev = clusters[-1]
                if s['bbox'][0] - prev['bbox'][2] < 40 and abs(s['bbox'][3] - prev['bbox'][3]) < 6:
                    prev['spans'].append(s)
                    prev['bbox'] = (min(prev['bbox'][0], s['bbox'][0]), min(prev['bbox'][1], s['bbox'][1]),
                                    max(prev['bbox'][2], s['bbox'][2]), max(prev['bbox'][3], s['bbox'][3]))
                    continue
            clusters.append(dict(kind='math' if m else 'text', spans=[s], bbox=tuple(s['bbox'])))
    # collapse into segments
    segs = []
    for c in clusters:
        if c['kind'] == 'br':
            if segs and segs[-1]['t'] == 'text':
                segs[-1]['s'] += ' '
            continue
        txt = ''.join(s['text'] for s in c['spans'])
        if c['kind'] == 'text':
            txt = txt.replace('\x00', '(').replace('\x01', ')')
            if segs and segs[-1]['t'] == 'text':
                segs[-1]['s'] += txt
            else:
                segs.append(dict(t='text', s=txt))
        else:
            st = txt.strip()
            if not st:
                continue
            if segs and segs[-1]['t'] == 'math' and not segs[-1].get('img'):
                segs[-1]['s'] += st
            else:
                segs.append(dict(t='math', s=st, bbox=[round(v, 2) for v in c['bbox']],
                                 size=round(c['spans'][0]['size'], 2)))
    # normalise
    out = []
    for s in segs:
        if s['t'] == 'text':
            t = re.sub(r'[ \t]+', ' ', s['s']).strip()
            if t:
                out.append(dict(t='text', s=t))
        else:
            out.append(s)
    return out


def grid_boxes(page):
    hs, vs = [], []
    for d in page.get_drawings():
        r = d['rect']
        if r.height < 2.5 and r.width > 25:
            hs.append((r.y0 + r.height / 2, r.x0, r.x1))
        elif r.width < 2.5 and r.height > 10:
            vs.append((r.x0 + r.width / 2, r.y0, r.y1))
    if len(vs) < 3 or len(hs) < 2:
        return []
    vs.sort()
    cl = []
    for x, y0, y1 in vs:
        if cl and abs(cl[-1]['x'] - x) < 3:
            cl[-1]['y0'] = min(cl[-1]['y0'], y0); cl[-1]['y1'] = max(cl[-1]['y1'], y1)
        else:
            cl.append(dict(x=x, y0=y0, y1=y1))
    if len(cl) < 3:
        return []
    y0 = min(c['y0'] for c in cl); y1 = max(c['y1'] for c in cl)
    xs = sorted(round(c['x'], 1) for c in cl)
    if xs[-1] - xs[0] < 150 or y1 - y0 < 30:
        return []
    # merge horizontal segments by y, then keep rows spanning the table width
    rows = {}
    for (y, a, bb) in hs:
        if not (y0 - 4 <= y <= y1 + 4):
            continue
        rows.setdefault(round(y, 0), []).append((a, bb))
    ys = []
    for y, segs in sorted(rows.items()):
        segs.sort()
        lo, hi = segs[0]
        for a, bb in segs[1:]:
            if a <= hi + 12:
                hi = max(hi, bb)
        if lo <= xs[0] + 8 and hi >= xs[-1] - 8:
            ys.append(round(y, 1))
    if len(ys) < 2:
        return []
    return [[xs[0] - 2, y0 - 3, xs[-1] + 2, y1 + 3]]


def local_margins(page):
    xs0, xs1 = [], []
    for b in page.get_text('dict')['blocks']:
        if b['type'] != 0:
            continue
        if b['bbox'][3] < 80 or b['bbox'][1] > page.rect.height - 80:
            continue
        xs0.append(b['bbox'][0]); xs1.append(b['bbox'][2])
    if not xs0:
        return 85.0, 510.0
    return min(xs0), max(xs1)


def rule_bands(page, units):
    """Bands between long horizontal rules that look like rule-only tables."""
    hs = []
    for d in page.get_drawings():
        r = d['rect']
        if r.height < 2.5 and r.width > 400:
            hs.append((round(r.y0 + r.height / 2, 1), r.x0, r.x1))
    hs = sorted(set(hs))
    bands = []
    for i in range(len(hs) - 1):
        y0, x0, x1 = hs[i]
        y1 = hs[i + 1][0]
        if y1 - y0 < 55 or y1 - y0 > 720:
            continue
        inside = [u for u in units if u['bbox'][1] >= y0 - 3 and u['bbox'][3] <= y1 + 3]
        if len(inside) < 4:
            continue
        nm = sum(1 for u in inside for sg in u['segs'] if sg['t'] == 'math')
        narrow = sum(1 for u in inside if (u['bbox'][2] - u['bbox'][0]) < (x1 - x0) * 0.32)
        caption = False
        for u in units:
            c0, c1 = u['bbox'][0], u['bbox'][2]
            t = ''.join(sg.get('s', '') for sg in u['segs'] if sg['t'] == 'text').strip().lower()
            ay = u['bbox'][1]
            if t.startswith('table') and ((y0 - 34 <= ay <= y0) or (y1 - 4 <= ay <= y1 + 42)):
                caption = True
                break
        if y0 < 96:
            continue
        if nm >= 4 and narrow >= 2 and caption:
            bands.append([x0 - 2, y0 - 2, x1 + 2, y1 + 2])
    # merge overlapping bands
    bands.sort()
    merged = []
    for b in bands:
        if merged and b[1] < merged[-1][3] - 2:
            merged[-1][2] = max(merged[-1][2], b[2]); merged[-1][3] = max(merged[-1][3], b[3])
        else:
            merged.append(b)
    return merged


def main():
    pages = []
    for pno, page in enumerate(doc, start=1):
        mx0, mx1 = local_margins(page)
        boxes = grid_boxes(page)
        units = []
        for b in page.get_text('dict')['blocks']:
            if b['type'] != 0:
                continue
            lines = block_lines(b)
            if not lines:
                continue
            segs = build_segments(lines)
            if not segs:
                continue
            sp = [s for l in lines for s in l['spans'] if s['text'].strip()]
            sizes = [s['size'] for s in sp]
            size = max(set(sizes), key=sizes.count)
            bold = any(('Bold' in s['font'] or 'Demi' in s['font'] or 'BX' in s['font']) for s in sp)
            mchars = sum(len(s['s']) for s in segs if s['t'] == 'math')
            total = sum(len(s['s']) for s in segs)
            x0 = min(s['bbox'][0] for s in sp); y0 = min(s['bbox'][1] for s in sp)
            x1 = max(s['bbox'][2] for s in sp); y1 = max(s['bbox'][3] for s in sp)
            centered = (x0 - mx0) > 14 and (mx1 - x1) > 14 and (x1 - x0) < (mx1 - mx0) - 30
            u = dict(kind='para', bbox=[round(x0, 2), round(y0, 2), round(x1, 2), round(y1, 2)],
                     size=round(size, 2), bold=bold, font=sp[0]['font'], align='center' if centered else 'left',
                     math_frac=round(mchars / max(1, total), 2), segs=segs, lines=len(lines),
                     in_table=any(bx[0] <= (x0 + x1) / 2 <= bx[2] and bx[1] <= (y0 + y1) / 2 <= bx[3] for bx in boxes))
            units.append(u)
        for b in rule_bands(page, units):
            boxes.append(b)
        for u in units:
            cx = (u['bbox'][0] + u['bbox'][2]) / 2
            cy = (u['bbox'][1] + u['bbox'][3]) / 2
            u['in_table'] = any(bx[0] <= cx <= bx[2] and bx[1] <= cy <= bx[3] for bx in boxes)
        tu = [u for u in units if u['in_table']]
        other = [u for u in units if not u['in_table']]
        units = sorted(other, key=lambda u: (round(u['bbox'][1], 1), u['bbox'][0]))
        if tu:
            tu.sort(key=lambda u: (round(u['bbox'][1], 1), u['bbox'][0]))
            t0 = min(u['bbox'][1] for u in tu)
            idx = sum(1 for u in units if u['bbox'][3] < t0)
            units = units[:idx] + tu + units[idx:]
        for ui, u in enumerate(units):
            u['id'] = f'p{pno}u{ui}'
            mi = 0
            marea = sum((s['bbox'][2] - s['bbox'][0]) * (s['bbox'][3] - s['bbox'][1])
                        for s in u['segs'] if s['t'] == 'math')
            barea = max(1.0, (u['bbox'][2] - u['bbox'][0]) * (u['bbox'][3] - u['bbox'][1]))
            whole_math = u['math_frac'] >= 0.40 or (u['math_frac'] >= 0.25 and marea / barea > 0.45) and len(u['segs']) >= 1
            u['whole_math'] = whole_math
            for s in u['segs']:
                if s['t'] == 'math':
                    s['id'] = f'p{pno}u{ui}m{mi}'; mi += 1
                    if whole_math:
                        s['img'] = True
                    else:
                        st = s['s']
                        s['img'] = False
        pages.append(dict(page=pno, width=round(page.rect.width, 1), height=round(page.rect.height, 1),
                          tables=boxes, units=units))
    with open('pages.json', 'w') as f:
        json.dump(pages, f, ensure_ascii=False)
    nu = sum(len(p['units']) for p in pages)
    nm = sum(1 for p in pages for u in p['units'] for s in u['segs'] if s['t'] == 'math' and s.get('img'))
    print('pages', len(pages), 'units', nu, 'math-img segs', nm)


if __name__ == '__main__':
    main()
